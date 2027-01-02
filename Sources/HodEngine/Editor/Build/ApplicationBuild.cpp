#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Build/ApplicationBuild.hpp"

#include "HodEngine/Editor/Asset.hpp"
#include "HodEngine/Editor/AssetDatabase.hpp"
#include "HodEngine/Editor/AssetType.hpp"
#include "HodEngine/Editor/Build/AndroidTools.hpp"
#include "HodEngine/Editor/CMakeHelper.hpp"
#include "HodEngine/Editor/ProductSettings.hpp"
#include "HodEngine/Editor/Project.hpp"

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/FileSystem/StdPath.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/Process/Process.hpp>
#include <HodEngine/Core/ScopedGuard.hpp>
#include <HodEngine/Game/StartupSettings.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>
#include <HodEngine/GameSystems/Resource/ResourceContainer.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>
#include <HodEngine/GameSystems/Resource/ResourceVariant.hpp>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <vector>
#include <string>
#include <string_view>
#include <utility>

namespace hod::inline editor
{
	namespace
	{
		/// @brief The folders of a resource's variants (see Cooker::Cook): the one of what doesn't vary per language, then each language's
		template<typename Function>
		void ForEachVariant(Function&& function)
		{
			function(ResourceVariant::UnlocalizedName);
			for (const ResourceVariant::LanguageEntry& languageEntry : ResourceVariant::LanguageEntries)
			{
				function(languageEntry.name);
			}
		}

		/// @brief What an identifier isn't on Android, its applicationId and its namespace (a Java package) being the same
		/// @return Why as the users read it, null if it can be
		const char* FindAndroidIdentifierError(const String& identifier)
		{
			constexpr std::string_view javaKeywords[] = {"abstract", "assert",    "boolean",   "break",  "byte",     "case",  "catch",      "char",         "class",
			                                             "const",    "continue",  "default",   "do",     "double",   "else",  "enum",       "extends",      "false",
			                                             "final",    "finally",   "float",     "for",    "goto",     "if",    "implements", "import",       "instanceof",
			                                             "int",      "interface", "long",      "native", "new",      "null",  "package",    "private",      "protected",
			                                             "public",   "return",    "short",     "static", "strictfp", "super", "switch",     "synchronized", "this",
			                                             "throw",    "throws",    "transient", "true",   "try",      "void",  "volatile",   "while"};

			std::string_view remaining(identifier.CStr(), identifier.Length());
			uint32_t         segmentCount = 0;
			while (true)
			{
				const size_t           dot = remaining.find('.');
				const std::string_view segment = remaining.substr(0, dot);
				if (segment.empty() || std::isalpha(static_cast<unsigned char>(segment[0])) == 0)
				{
					return "each of its parts starts with a letter";
				}
				for (char character : segment)
				{
					if (std::isalnum(static_cast<unsigned char>(character)) == 0 && character != '_')
					{
						return "only letters without accent, digits and '_' between its dots";
					}
				}
				for (std::string_view keyword : javaKeywords)
				{
					if (segment == keyword)
					{
						return "one of its parts is a keyword of Java";
					}
				}
				++segmentCount;
				if (dot == std::string_view::npos)
				{
					return segmentCount >= 2 ? nullptr : "at least two parts, separated by a dot";
				}
				remaining.remove_prefix(dot + 1);
			}
		}

		/// @brief The tags of a file copied from a template ([[NAME]]) replaced by their values
		struct TemplateValue
		{
			const char* _tag;
			String      _value;
		};

		/// @return false (with an error) if it can't be read or written
		bool FillTemplate(const Path& path, const Vector<TemplateValue>& values)
		{
			String content;
			if (FileSystem::GetInstance()->ReadAllText(path, content) == false)
			{
				OUTPUT_ERROR("Build error : cannot open {}", path);
				return false;
			}
			for (const TemplateValue& value : values)
			{
				uint32_t position = 0;
				while ((position = content.Find(value._tag, position)) != String::Npos)
				{
					content.Replace(position, static_cast<uint32_t>(std::strlen(value._tag)), value._value);
					position += value._value.Length();
				}
			}
			if (FileSystem::GetInstance()->WriteAllText(path, content) == false)
			{
				OUTPUT_ERROR("Build error : cannot write {}", path);
				return false;
			}
			return true;
		}

		Path GetResourcePath(const Path& dirPath, std::string_view variant, const UID& uid)
		{
			return dirPath / variant / (uid.ToString() + ".res").CStr();
		}

		/// @brief What it holds removed, the folder kept (an explorer may show it); nothing to do without it. Through std::filesystem: what it holds
		/// may have any name (an executable named as the game)
		/// @return false (with an error) if something can't be removed: a file in use, the game launched from there
		bool EmptyDirectory(const Path& directory)
		{
			if (FileSystem::GetInstance()->Exists(directory) == false)
			{
				return true;
			}
			// What it holds listed and the reason of a failure: std::filesystem, FileSystem has neither
			const std::filesystem::path path = ToStdPath(directory);
			std::error_code             error;
			for (std::filesystem::directory_iterator entry(path, error); error.value() == 0 && entry != std::filesystem::directory_iterator(); entry.increment(error))
			{
				if (std::filesystem::remove_all(entry->path(), error) == static_cast<std::uintmax_t>(-1))
				{
					break;
				}
			}
			if (error.value() != 0)
			{
				OUTPUT_ERROR("Build error : can't empty {}: {} (the game launched from there?)", directory, error.message());
				return false;
			}
			return true;
		}

		/// @brief The APKs of the previous builds (of other versions, other names) removed: once a build failed, none is there to be taken for its own
		/// @return false (with an error) if one can't be
		bool RemoveApks(const Path& directory)
		{
			std::error_code error;
			for (std::filesystem::directory_iterator entry(ToStdPath(directory), error); error.value() == 0 && entry != std::filesystem::directory_iterator();
			     entry.increment(error))
			{
				if (entry->path().extension() == ".apk" && FileSystem::GetInstance()->Remove(FromStdPath(entry->path())) == false)
				{
					OUTPUT_ERROR("Build error : can't remove {}", FromStdPath(entry->path()));
					return false;
				}
			}
			if (error.value() != 0)
			{
				OUTPUT_ERROR("Build error : can't list {}: {}", directory, error.message());
				return false;
			}
			return true;
		}
	}

	/// @brief
	/// @param platform
	/// @param config
	ApplicationBuild::ApplicationBuild(Platform platform, Config config)
	: _platform(platform)
	, _config(config)
	{
		_checkStep = AddStep("Check");
		_prepareStep = AddStep("Prepare");
		_cookStep = AddStep("Cook"); // Before the code: what fails there is known sooner
		if (_platform != Platform::Android)
		{
			_configureStep = AddStep("Configure");
			_buildStep = AddStep("Build");
			_installStep = AddStep("Install");
		}
		_datasStep = AddStep("Datas");
		if (_platform == Platform::Android)
		{
			_androidStudioProjectStep = AddStep("Android Studio project");
			_apkStep = AddStep("APK");
		}
	}

	/// @brief
	/// @return
	Platform ApplicationBuild::GetPlatform() const
	{
		return _platform;
	}

	/// @brief
	/// @return
	Config ApplicationBuild::GetConfig() const
	{
		return _config;
	}

	/// @brief
	/// @param platform
	/// @return
	const char* ApplicationBuild::GetPlatformName(Platform platform)
	{
		switch (platform)
		{
			case Platform::Windows:
				return "Windows";
			case Platform::MacOs:
				return "macOS";
			case Platform::Linux:
				return "Linux";
			case Platform::Android:
				return "Android";
			case Platform::Ios:
				return "iOS";
			default:
				return "";
		}
	}

	/// @brief
	/// @param platform
	/// @param config
	/// @return
	Path ApplicationBuild::GetDirPath(Platform platform, Config config)
	{
		return Project::GetInstance()->GetBuildDirPath() / GetPlatformName(platform) / Path(ToString(config));
	}

	/// @brief
	/// @param platform
	/// @param config
	/// @return
	Path ApplicationBuild::GetSymbolsDirPath(Platform platform, Config config)
	{
		return Project::GetInstance()->GetBuildDirPath() / GetPlatformName(platform) / fmt::format("{}-Symbols", ToString(config)).c_str();
	}

	/// @brief
	/// @return
	Path ApplicationBuild::GetOutputPath() const
	{
		return GetDirPath(_platform, _config);
	}

	/// @brief
	/// @param settings
	/// @param config
	/// @return
	String ApplicationBuild::GetApkFileName(const ProductSettings& settings, Config config)
	{
		String name = settings.GetExecutableName();
		if (name.Empty())
		{
			name = settings._identifier; // Its name only has what a file name can't
		}
		const ProductVersion& version = settings._version;
		return fmt::format("{}-{}.{}.{}{}.apk", name, version._major, version._minor, version._patch, config == Config::Shipping ? "-unsigned" : "").c_str();
	}

	/// @brief
	/// @param platform
	/// @param config
	/// @param reason
	/// @return
	bool ApplicationBuild::IsInstalled(Platform platform, Config config, String& reason)
	{
		const Path             distDirPath = CMakeHelper::GetInstalledCmakeDirPath().ParentPath();
		const std::string_view configName = ToString(config);
		std::string            lowerConfigName(configName);
		for (char& character : lowerConfigName)
		{
			character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
		}

		auto isInstalledFor = [&](std::string_view abi)
		{
			const Path targetsPath =
				distDirPath / "platforms" / Path(ToString(platform)) / Path(abi) / "static" / "cmake" / fmt::format("HodEngineTargets-{}.cmake", lowerConfigName).c_str();
			if (FileSystem::GetInstance()->Exists(targetsPath))
			{
				return true;
			}
			reason = fmt::format("The engine isn't installed for {} {} in {}: install it, its preset *-{}-static ({} missing)", GetPlatformName(platform), abi, configName,
			                     lowerConfigName, targetsPath)
			             .c_str();
			return false;
		};
		if (platform == Platform::Android)
		{
			const BuildSettings* buildSettings = BuildSettings::Get();
			const Vector<String> abis = (buildSettings != nullptr ? *buildSettings : BuildSettings())._abi._android.Get(config).GetAbis();
			for (const String& abi : abis)
			{
				if (isInstalledFor(std::string_view(abi.CStr(), abi.Length())) == false)
				{
					return false;
				}
			}
			return true;
		}
		return isInstalledFor(CMakeHelper::GetCurrentAbi()); // A desktop platform: the editor's
	}

	/// @brief
	/// @return
	bool ApplicationBuild::RunMainThreadSteps()
	{
		auto check = [this]()
		{
			// Every refusal seen at once. ProductSettings registered by the Project
			bool succeeded = CheckStartupScene();
			if (const ProductSettings* productSettings = ProductSettings::Get(); productSettings != nullptr)
			{
				_productSettings = *productSettings; // Read by the next steps, in the background
				for (const String& error : CheckProductSettings(*productSettings, _platform))
				{
					OUTPUT_ERROR("Build error : {}", error);
					succeeded = false;
				}
			}
			if (const BuildSettings* buildSettings = BuildSettings::Get(); buildSettings != nullptr)
			{
				_buildSettings = *buildSettings;
				for (const String& error : CheckBuildSettings(*buildSettings, _platform, _config))
				{
					OUTPUT_ERROR("Build error : {}", error);
					succeeded = false;
				}
			}
			if (String reason; IsInstalled(_platform, _config, reason) == false) // Asked for by the menu too: its settings may have changed before a Retry
			{
				OUTPUT_ERROR("Build error : {}", reason);
				succeeded = false;
			}
			if (_platform == Platform::Android)
			{
				for (const String& missing : AndroidTools::FindMissing())
				{
					OUTPUT_ERROR("Build error : {}", missing);
					succeeded = false;
				}
			}
			return succeeded;
		};
		return RunStep(_checkStep, check);
	}

	/// @brief
	void ApplicationBuild::ExecuteSteps()
	{
		const Project&         project = *Project::GetInstance();
		const Path             buildDir = GetDirPath(_platform, _config);
		const Path             projectDir = project.GetProjectPath().ParentPath();
		const std::string_view config = ToString(_config); // Its CMAKE_BUILD_TYPE
		// One per config: Ninja builds one, alternating them in one folder would build everything again each time
		const Path intermediateDir = project.GetCacheBuildDirPath() / fmt::format("{}-{}", ToString(_platform), config).c_str();

		auto prepare = [&]()
		{
			for (const Path& directory : {buildDir, intermediateDir})
			{
				if (FileSystem::GetInstance()->CreateDirectories(directory) == false)
				{
					OUTPUT_ERROR("Build error : cannot create {}", directory);
					return false;
				}
			}
			if (_platform == Platform::Android && RemoveApks(buildDir) == false)
			{
				return false;
			}
			return project.GenerateProjectCMakeLists();
		};
		if (RunStep(_prepareStep, prepare) == false)
		{
			return;
		}

		Vector<UID> cooked;
		if (RunStep(_cookStep, [&]() { return Cook(cooked); }) == false)
		{
			return;
		}

		if (_platform != Platform::Android)
		{
			// What is delivered, then what is kept aside (nothing but in Shipping, see HodEngineConfig.cmake); what a previous build installed removed
			// first: an executable renamed since would stay next to the new one (Datas made again after)
			const Path symbolsDir = GetSymbolsDirPath(_platform, _config);
			auto       install = [&]()
			{
				return EmptyDirectory(buildDir) && EmptyDirectory(symbolsDir) && CMakeHelper::Install(intermediateDir, config, "Runtime") &&
				       CMakeHelper::Install(intermediateDir, config, "Symbols", symbolsDir);
			};
			if (RunStep(_configureStep, [&]() { return CMakeHelper::Configure(projectDir, intermediateDir, buildDir, CMakeHelper::Target::Application, config); }) == false ||
			    RunStep(_buildStep, [&]() { return CMakeHelper::Build(intermediateDir, config); }) == false || RunStep(_installStep, install) == false)
			{
				return;
			}
		}

		if (RunStep(_datasStep, [&]() { return CopyDatas(buildDir, cooked); }) == false)
		{
			return;
		}

		if (_platform == Platform::Android && RunStep(_androidStudioProjectStep, [&]() { return MakeAndroidStudioProject(buildDir); }))
		{
			RunStep(_apkStep, [&]() { return BuildApk(buildDir); });
		}
	}

	/// @brief
	/// @param settings
	/// @param platform
	/// @return
	Vector<String> ApplicationBuild::CheckProductSettings(const ProductSettings& settings, Platform platform)
	{
		Vector<String> errors;
		if (settings._name.Empty())
		{
			errors.PushBack("the game has no name: set one in Edit > Project Settings (ProductSettings)");
		}
		// Android has no executable: its library is the one its activity loads (lib<Project>.so), never seen by the players
		const bool hasExecutable = platform != Platform::Android;
		if (hasExecutable && settings.GetExecutableName().Empty() && (settings._name.Empty() == false || settings._executableName.Empty() == false))
		{
			const String& source = settings._executableName.Empty() ? settings._name : settings._executableName;
			errors.PushBack(
				fmt::format("the game's executable has no name once \"{}\" made a file name: set Executable Name in Edit > Project Settings (ProductSettings)", source).c_str());
		}
		// Windows' version resource has 16 bits for each (hod_add_product_identity)
		const ProductVersion& version = settings._version;
		constexpr uint32_t    maxWindowsNumber = 65535;
		if (platform == Platform::Windows && (version._major > maxWindowsNumber || version._minor > maxWindowsNumber || version._patch > maxWindowsNumber))
		{
			errors.PushBack(fmt::format("the game's version {}.{}.{} has a number over {}, Windows' limit: set Version in Edit > Project Settings (ProductSettings)",
			                            version._major, version._minor, version._patch, maxWindowsNumber)
			                    .c_str());
		}
		if (platform == Platform::Android)
		{
			if (settings._identifier.Empty())
			{
				errors.PushBack("the game has no identifier, Android knows it by it (com.studio.game): set Identifier in Edit > Project Settings (ProductSettings)");
			}
			else if (const char* error = FindAndroidIdentifierError(settings._identifier); error != nullptr)
			{
				errors.PushBack(fmt::format("the game's identifier \"{}\" can't be Android's, {} (com.studio.game): set Identifier in Edit > Project Settings (ProductSettings)",
				                            settings._identifier, error)
				                    .c_str());
			}
			if (version.GetAndroidVersionCode() == 0)
			{
				errors.PushBack(fmt::format("the game's version {}.{}.{} can't be Android's, from 0.0.1 to 2099.999.999 (999 at most for minor and patch): set Version in Edit > "
				                            "Project Settings (ProductSettings)",
				                            version._major, version._minor, version._patch)
				                    .c_str());
			}
		}
		return errors;
	}

	/// @brief
	/// @param settings
	/// @param platform
	/// @param config
	/// @return
	Vector<String> ApplicationBuild::CheckBuildSettings(const BuildSettings& settings, Platform platform, Config config)
	{
		Vector<String> errors;
		if (platform == Platform::Android && settings._abi._android.Get(config).GetAbis().Empty())
		{
			errors.PushBack(fmt::format("no processor is chosen for Android in {}: check arm64 or x86_64 in File > Build > Build Settings", ToString(config)).c_str());
		}
		return errors;
	}

	/// @brief
	/// @param text
	/// @return
	String ApplicationBuild::MakeAndroidString(const String& text)
	{
		String result = "\"";
		for (char character : text)
		{
			const unsigned char byte = static_cast<unsigned char>(character);
			if (byte < 0x20 || byte == 0x7F)
			{
				continue;
			}
			switch (character)
			{
				case '\\': result += "\\\\"; break;
				case '"': result += "\\\""; break;
				case '\'': result += "\\'"; break;
				case '&': result += "&amp;"; break;
				case '<': result += "&lt;"; break;
				case '>': result += "&gt;"; break;
				default: result.PushBack(character); break; // The bytes of UTF-8 kept
			}
		}
		result += "\"";
		return result;
	}

	/// @brief
	/// @return
	bool ApplicationBuild::CheckStartupScene()
	{
		const StartupSettings* startupSettings = StartupSettings::Get();
		const UID              startupScene = (startupSettings != nullptr) ? startupSettings->_scene.GetUid() : UID::INVALID_UID;
		if (startupScene.IsValid() == false)
		{
			OUTPUT_ERROR("Build error : no startup scene, set one in Edit > Project Settings (StartupSettings) or with \"Set as startup scene\" in the asset browser");
			return false;
		}
		std::shared_ptr<Asset> asset = AssetDatabase::GetInstance()->Find(startupScene);
		if (asset == nullptr)
		{
			OUTPUT_ERROR("Build error : the startup scene {} isn't in the project anymore, set another one", startupScene.ToString());
			return false;
		}
		_startupScene = startupScene;
		_startupSceneName = asset->GetName();
		return true;
	}

	/// @brief
	/// @param projectSettingsDirPath
	/// @param roots
	/// @return
	bool ApplicationBuild::CollectSettingsReferences(const Path& projectSettingsDirPath, Vector<DependencyLink>& roots)
	{
		if (FileSystem::GetInstance()->Exists(projectSettingsDirPath) == false)
		{
			return true; // Every setting with its default value
		}

		std::vector<std::filesystem::path> files;
		try
		{
			for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(ToStdPath(projectSettingsDirPath)))
			{
				if (entry.is_regular_file() && entry.path().extension() == ".json" && ProjectSettingsManager::IsLocalFile(FromStdPath(entry.path())) == false)
				{
					files.push_back(entry.path());
				}
			}
		}
		catch (const std::exception& e)
		{
			OUTPUT_ERROR("Build error : {}", e.what());
			return false;
		}
		std::sort(files.begin(), files.end()); // The same order on each build

		for (const std::filesystem::path& file : files)
		{
			const Path         path = FromStdPath(file);
			Document           document;
			DocumentReaderJson documentReader;
			if (documentReader.Read(document, path) == false)
			{
				OUTPUT_ERROR("Build error : the project setting {} can't be read", path);
				return false;
			}
			Vector<UID> uids;
			ResourceRefBase::CollectUids(document.GetRootNode(), uids);
			for (const UID& uid : uids)
			{
				roots.PushBack({uid, path.GetString()});
			}
		}
		return true;
	}

	/// @brief
	/// @param cooked
	/// @return
	bool ApplicationBuild::Cook(Vector<UID>& cooked) const
	{
		Vector<DependencyLink> roots;
		if (CollectSettingsReferences(Project::GetInstance()->GetProjectSettingsDirPath(), roots) == false)
		{
			return false;
		}

		const Path cookedDirPath = GetCookedDirPath(_platform, _config);
		uint32_t   cookedCount = 0;
		uint32_t   upToDateCount = 0;
		uint32_t   failedCount = 0;
		uint32_t   missingCount = 0;
		auto       visit = [&](const DependencyLink& link, Vector<DependencyLink>& dependencies)
		{
			std::shared_ptr<Asset> asset = AssetDatabase::GetInstance()->FindSnapshot(link._uid);
			if (asset == nullptr)
			{
				OUTPUT_WARNING("Cook: {} references {}, not in the project: left out", link._referrer, link._uid.ToString());
				++missingCount;
				return false;
			}
			if (AssetDatabase::GetInstance()->FindAssetType(asset->GetType()) == nullptr)
			{
				OUTPUT_WARNING("Cook: {} left out, its type isn't known (its plugin disabled?)", asset->GetPath());
				return false;
			}
			Cooker* cooker = AssetDatabase::GetInstance()->AcquireCooker(asset->GetType());
			if (cooker == nullptr)
			{
				return false; // Its type has no resource
			}
			ScopedGuard releaseCooker = [cooker]() { AssetDatabase::GetInstance()->ReleaseCooker(cooker); };

			// Up to date: each variant it has, as the editor's ResourceManager checks a resource (see Project); its dependencies read with its header
			bool        found = false;
			bool        upToDate = true;
			Vector<UID> mandatory;
			Vector<UID> soft;
			ForEachVariant(
				[&](std::string_view variant)
				{
					const Path path = GetResourcePath(cookedDirPath, variant, link._uid);
					if (FileSystem::GetInstance()->Exists(path) == false)
					{
						return;
					}
					ResourceContainer resource;
					const bool        read = resource.LoadDependencies(path, ReferenceFilter::All);
					upToDate &= read && resource.GetAssetContentHash() == asset->GetContentHash() && resource.GetCookerVersion() == cooker->GetCookerVersion();
					if (found == false && read)
					{
						mandatory = resource.GetMandatoryDependencies(); // The same in each variant
						soft = resource.GetSoftDependencies();
					}
					found = true;
				});

			if (found && upToDate)
			{
				++upToDateCount;
			}
			else
			{
				OUTPUT_MESSAGE("Cook {}", asset->GetPath());
				if (cooker->Cook(*asset, std::to_underlying(_platform), std::to_underlying(_config), std::to_underlying(ResourceVariant::Language::All), 0) == false)
				{
					OUTPUT_ERROR("Build error : {} couldn't be cooked", asset->GetPath());
					++failedCount; // The others cooked still: every error seen at once. Its dependencies not known: not followed
					return false;
				}
				++cookedCount;
				mandatory = cooker->GetMandatoryDependencies(); // As written in its resource
				soft = cooker->GetSoftDependencies();

				// Its variants of before it doesn't make anymore (it may vary otherwise now) removed once the new ones are written, each replacing its
				// file at once: the folder is the editor's too for its platform in Development (see Project), a resource it loads never missing
				ForEachVariant(
					[&](std::string_view variant)
					{
						const Path path = GetResourcePath(cookedDirPath, variant, link._uid);
						if (FileSystem::GetInstance()->Exists(path) == false)
						{
							return;
						}
						ResourceContainer resource;
						if (resource.LoadHeader(path) && resource.GetAssetContentHash() == asset->GetContentHash() && resource.GetCookerVersion() == cooker->GetCookerVersion())
						{
							return; // Written by this cook
						}
						if (FileSystem::GetInstance()->Remove(path) == false)
						{
							OUTPUT_WARNING("Cook: {} couldn't be removed", path);
						}
					});
			}

			cooked.PushBack(link._uid);
			const String referrer = asset->GetPath().GetString();
			for (const Vector<UID>* kind : {&mandatory, &soft})
			{
				for (const UID& dependency : *kind)
				{
					dependencies.PushBack({dependency, referrer});
				}
			}
			return true;
		};
		const uint32_t reachedCount = WalkDependencies(roots, visit);

		OUTPUT_MESSAGE("Cook: {} reached from {} references of the project settings, {} cooked, {} up to date, {} failed, {} missing", reachedCount, roots.Size(),
		               cookedCount, upToDateCount, failedCount, missingCount);
		return failedCount == 0;
	}

	/// @brief
	/// @param buildDir
	/// @param cooked
	/// @return
	bool ApplicationBuild::CopyDatas(const Path& buildDir, const Vector<UID>& cooked) const
	{
		const Path  dataDirPath = buildDir / "Datas";
		const Path  cookedDirPath = GetCookedDirPath(_platform, _config);
		FileSystem* fileSystem = FileSystem::GetInstance();

		// Without what was removed since: a resource, a settings file
		if ((fileSystem->Exists(dataDirPath) && fileSystem->RemoveAll(dataDirPath) == false) || fileSystem->CreateDirectories(dataDirPath) == false)
		{
			OUTPUT_ERROR("Build error : {} can't be emptied", dataDirPath);
			return false;
		}

		// Those of the project only: the platform's folder also keeps those of the assets removed. Every failure seen
		bool copied = true;
		for (const UID& uid : cooked)
		{
			ForEachVariant(
				[&](std::string_view variant)
				{
					const Path source = GetResourcePath(cookedDirPath, variant, uid);
					if (fileSystem->Exists(source) == false)
					{
						return;
					}
					const Path destination = GetResourcePath(dataDirPath, variant, uid);
					if (fileSystem->CreateDirectories(destination.ParentPath()) == false || fileSystem->CopyFile(source, destination, true) == false)
					{
						OUTPUT_ERROR("Build error : {} can't be copied to {}", source, destination);
						copied = false;
					}
				});
		}

		// Loaded by Application::InitModules, absent when every setting has its default value: one file per settings class (see
		// ProjectSettingsManager::GetFilePath). Not ProductSettings nor BuildSettings, the editor's: the game's identity is in its executable (ProductIdentity,
		// hod_add_product_identity, from Cache/Generated/ProductSettings.cmake); nor the local options, this user's
		Path projectSettingsDirPath = Project::GetInstance()->GetProjectSettingsDirPath();
		if (fileSystem->Exists(projectSettingsDirPath))
		{
			const Path   dataProjectSettingsDirPath = dataDirPath / "ProjectSettings";
			const String productSettingsFileName = ProjectSettingsManager::GetFilePath(Path(), ProductSettings::GetReflectionDescriptor()).Filename().GetString();
			const String buildSettingsFileName = ProjectSettingsManager::GetFilePath(Path(), BuildSettings::GetReflectionDescriptor()).Filename().GetString();
			if (fileSystem->CreateDirectories(dataProjectSettingsDirPath) == false)
			{
				OUTPUT_ERROR("Build error : {} can't be created", dataProjectSettingsDirPath);
				return false;
			}
			try
			{
				// Listed through std::filesystem: FileSystem doesn't list a folder
				for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(ToStdPath(projectSettingsDirPath)))
				{
					const Path file = FromStdPath(entry.path());
					if (entry.is_regular_file() == false || file.Filename().GetString() == productSettingsFileName ||
					    file.Filename().GetString() == buildSettingsFileName || ProjectSettingsManager::IsLocalFile(file))
					{
						continue;
					}
					if (fileSystem->CopyFile(file, dataProjectSettingsDirPath / file.Filename(), true) == false)
					{
						OUTPUT_ERROR("Build error : {} can't be copied to {}", file, dataProjectSettingsDirPath);
						copied = false;
					}
				}
			}
			catch (const std::exception& e)
			{
				OUTPUT_ERROR("Build error : {}", e.what());
				return false;
			}
		}
		if (copied == false)
		{
			return false;
		}

		// What the application loads first (a scene is the same in every language): refused here rather than once launched
		const Path startupScenePath = GetResourcePath(dataDirPath, ResourceVariant::UnlocalizedName, _startupScene);
		if (FileSystem::GetInstance()->Exists(startupScenePath) == false)
		{
			OUTPUT_ERROR("Build error : the startup scene {} has no resource ({} missing)", _startupSceneName, startupScenePath);
			return false;
		}
		return true;
	}

	/// @brief
	/// @param buildDir
	/// @return
	bool ApplicationBuild::MakeAndroidStudioProject(const Path& buildDir) const
	{
		Path projectDir = Project::GetInstance()->GetProjectPath().ParentPath();
		Path source = FileSystem::GetExecutablePath().ParentPath() / "Templates" / "AndroidStudio";
		Path destination = buildDir / "AndroidStudioProject";

		try
		{
			const auto copyOptions = std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing;

			std::filesystem::copy(ToStdPath(source), ToStdPath(destination), copyOptions);
		}
		catch (std::filesystem::filesystem_error& e)
		{
			OUTPUT_ERROR("Build error : {}", e.what());
			return false;
		}

		Path dataDirPath = buildDir / "Datas";
		Path cmakeLists = projectDir / "CMakeLists.txt";

		Path   installDir(HOD_INSTALL_PREFIX);
		Path   externalJarDirPath = installDir / "platforms" / "android" / "jar";
		Path   jniLibsDirPath = installDir / "platforms" / "android" / "jniLibs" / Path(ToString(_config)); // What its config packages (none in Shipping)
		Path   engineDirPath = installDir / "cmake";
		String projectBuildType = "Application";

		engineDirPath.PortableSeparator();

		// Its config whatever Gradle's build type (debug, release: the APK's signature), which gives CMake its own
		std::string cmakeArgs =
			fmt::format("\"-DHodEngine_DIR={}\", \"-DHOD_PROJECT_BUILD_TYPE={}\", \"-DCMAKE_BUILD_TYPE={}\"", engineDirPath, projectBuildType, ToString(_config));

		dataDirPath.PortableSeparator();
		cmakeLists.PortableSeparator();
		externalJarDirPath.PortableSeparator();
		jniLibsDirPath.PortableSeparator();

		// Its identifier and its version checked by CheckProductSettings; the runtime module is the library the activity loads
		const ProductVersion& version = _productSettings._version;
		const String          runtimeModuleName = Project::GetRuntimeModuleName(Project::GetInstance()->GetName());
		const Path            appDirPath = destination / "app";

		std::string abis; // "arm64-v8a", "x86_64"
		for (const String& abi : _buildSettings._abi._android.Get(_config).GetAbis())
		{
			abis += fmt::format("{}\"{}\"", abis.empty() ? "" : ", ", abi);
		}

		// The engine's Vulkan validation layer, in the jniLibs of Development whatever the project asks for
		const String excludedJniLibs = _buildSettings.HasValidationLayers(_config) ? "" : "\"**/libVkLayer_khronos_validation.so\"";

		return FillTemplate(destination / "settings.gradle.kts", {{"[[PROJECT_NAME]]", runtimeModuleName}}) &&
		       FillTemplate(appDirPath / "build.gradle.kts", {{"[[PRODUCT_IDENTIFIER]]", _productSettings._identifier},
		                                                      {"[[PRODUCT_VERSION_CODE]]", fmt::format("{}", version.GetAndroidVersionCode()).c_str()},
		                                                      {"[[PRODUCT_VERSION]]", fmt::format("{}.{}.{}", version._major, version._minor, version._patch).c_str()},
		                                                      {"[[PROJECT_GAME_DATAS]]", dataDirPath.GetString()},
		                                                      {"[[PROJECT_GAME_CMAKELIST]]", cmakeLists.GetString()},
		                                                      {"[[PROJECT_CMAKE_ARGS]]", cmakeArgs.c_str()},
		                                                      {"[[PROJECT_ABIS]]", abis.c_str()},
		                                                      {"[[EXCLUDED_JNI_LIBS]]", excludedJniLibs},
		                                                      {"[[EXTERNAL_JAR_DIR]]", externalJarDirPath.GetString()},
		                                                      {"[[JNI_LIBS_DIR]]", jniLibsDirPath.GetString()}}) &&
		       FillTemplate(appDirPath / "src" / "main" / "AndroidManifest.xml", {{"[[PROJECT_NAME]]", runtimeModuleName}}) &&
		       FillTemplate(appDirPath / "src" / "main" / "res" / "values" / "strings.xml", {{"[[PRODUCT_NAME]]", MakeAndroidString(_productSettings._name)}});
	}

	/// @brief
	/// @param buildDir
	/// @return
	bool ApplicationBuild::BuildApk(const Path& buildDir) const
	{
		Path javaHomePath;
		Path sdkPath;
		if (AndroidTools::FindJavaHome(javaHomePath) == false || AndroidTools::FindSdk(sdkPath) == false)
		{
			OUTPUT_ERROR("Build error : Java or the Android SDK isn't there anymore"); // Checked first, see RunMainThreadSteps
			return false;
		}

		const bool shipping = _config == Config::Shipping;
		const Path projectDirPath = buildDir / "AndroidStudioProject";

		// Packaged from nothing: Gradle would change the previous one in place, leaving what was in it as a hole, its size kept
		const Path outputsDirPath = projectDirPath / "app" / "build" / "outputs" / "apk";
		if (EmptyDirectory(outputsDirPath) == false)
		{
			return false;
		}

		// Its wrapper as gradlew runs it, without a shell in between (gradlew.bat would need cmd.exe and its quoting)
		Process::Desc desc;
		desc._program = AndroidTools::GetJavaPath(javaHomePath).GetString();
		desc._arguments = {"-Dorg.gradle.appname=gradlew", "-jar", (projectDirPath / "gradle" / "wrapper" / "gradle-wrapper.jar").GetString(),
		                   shipping ? "assembleRelease" : "assembleDebug", "--console=plain"};
		desc._workingDirectory = projectDirPath;
		desc._environment = {{"JAVA_HOME", javaHomePath.GetString()}, {"ANDROID_HOME", sdkPath.GetString()}, {"ANDROID_SDK_ROOT", ""}}; // Refused when they differ
		OUTPUT_MESSAGE("Execute: gradlew {} (Java: {}, Android SDK: {})", shipping ? "assembleRelease" : "assembleDebug", javaHomePath, sdkPath);
		if (Process::RunToOutput(std::move(desc)) == false)
		{
			OUTPUT_ERROR("Build error : Gradle failed, what it says is above");
			return false;
		}

		const Path builtApkPath = shipping ? outputsDirPath / "release" / "app-release-unsigned.apk" : outputsDirPath / "debug" / "app-debug.apk";
		const Path apkPath = buildDir / GetApkFileName(_productSettings, _config);
		if (FileSystem::GetInstance()->CopyFile(builtApkPath, apkPath, true) == false)
		{
			OUTPUT_ERROR("Build error : {} can't be copied to {}", builtApkPath, apkPath);
			return false;
		}
		OUTPUT_MESSAGE("APK: {}", apkPath);
		if (shipping)
		{
			OUTPUT_WARNING("This APK isn't signed: no device installs it until it is, with the game's own key (apksigner, in the SDK's build-tools)");
		}
		return true;
	}
}
