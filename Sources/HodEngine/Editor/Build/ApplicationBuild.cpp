#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Build/ApplicationBuild.hpp"

#include "HodEngine/Editor/AssetDatabase.hpp"
#include "HodEngine/Editor/CMakeHelper.hpp"
#include "HodEngine/Editor/Project.hpp"

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Game/StartupSettings.hpp>

#include <fmt/format.h>

#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>

namespace hod::inline editor
{
	/// @brief
	/// @param platform
	ApplicationBuild::ApplicationBuild(Platform platform)
	: _platform(platform)
	{
		_checkStep = AddStep("Check");
		_prepareStep = AddStep("Prepare");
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
		}
	}

	/// @brief
	/// @return
	ApplicationBuild::Platform ApplicationBuild::GetPlatform() const
	{
		return _platform;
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
			case Platform::Macos:
				return "macOS";
			case Platform::Linux:
				return "Linux";
			case Platform::Android:
				return "Android";
		}
		return "";
	}

	/// @brief
	/// @return
	Path ApplicationBuild::GetOutputPath() const
	{
		Path buildDir = Project::GetInstance()->GetBuildDirPath();
		if (_platform == Platform::Android)
		{
			return buildDir / "AndroidStudioProject";
		}
		return buildDir;
	}

	/// @brief
	/// @return
	bool ApplicationBuild::RunMainThreadSteps()
	{
		return RunStep(_checkStep, []() { return CheckStartupScene(); });
	}

	/// @brief
	void ApplicationBuild::ExecuteSteps()
	{
		const Project& project = *Project::GetInstance();
		const Path     buildDir = project.GetBuildDirPath();
		const Path     projectDir = project.GetProjectPath().ParentPath();
		const Path     intermediateDir = project.GetCacheBuildDirPath() / Path(CMakeHelper::GetCurrentPlatform());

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
			return project.GenerateProjectCMakeLists();
		};
		if (RunStep(_prepareStep, prepare) == false)
		{
			return;
		}

		if (_platform != Platform::Android)
		{
			if (RunStep(_configureStep, [&]() { return CMakeHelper::Configure(projectDir, intermediateDir, buildDir, CMakeHelper::Target::Retail); }) == false ||
			    RunStep(_buildStep, [&]() { return CMakeHelper::Build(intermediateDir, "Release"); }) == false ||
			    RunStep(_installStep, [&]() { return CMakeHelper::Install(intermediateDir, "Release"); }) == false)
			{
				return;
			}
		}

		if (RunStep(_datasStep, [&]() { return CopyDatas(buildDir); }) == false)
		{
			return;
		}

		if (_platform == Platform::Android)
		{
			RunStep(_androidStudioProjectStep, [&]() { return MakeAndroidStudioProject(buildDir); });
		}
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
		if (AssetDatabase::GetInstance()->Find(startupScene) == nullptr)
		{
			OUTPUT_ERROR("Build error : the startup scene {} isn't in the project anymore, set another one", startupScene.ToString());
			return false;
		}
		return true;
	}

	/// @brief
	/// @param buildDir
	/// @return
	bool ApplicationBuild::CopyDatas(const Path& buildDir)
	{
		Path dataDirPath = buildDir / "Datas";
		if (FileSystem::GetInstance()->CreateDirectories(dataDirPath) == false)
		{
			OUTPUT_ERROR("Build error : cannot create {}", dataDirPath);
			return false;
		}

		try
		{
			for (const auto& entry : std::filesystem::directory_iterator(Project::GetInstance()->GetResourceDirPath().GetString().CStr()))
			{
				const std::filesystem::path& source = entry.path();
				if (std::filesystem::is_regular_file(source))
				{
					std::filesystem::path destination = dataDirPath.GetString().CStr() / source.filename();
					std::filesystem::copy(source, destination, std::filesystem::copy_options::overwrite_existing);
				}
			}

			// Loaded by Application::InitModules, absent when every setting has its default value
			Path projectSettingsDirPath = Project::GetInstance()->GetProjectSettingsDirPath();
			if (FileSystem::GetInstance()->Exists(projectSettingsDirPath))
			{
				Path dataProjectSettingsDirPath = dataDirPath / "ProjectSettings";
				std::filesystem::remove_all(dataProjectSettingsDirPath.GetString().CStr()); // Without the settings files removed since
				std::filesystem::copy(projectSettingsDirPath.GetString().CStr(), dataProjectSettingsDirPath.GetString().CStr(), std::filesystem::copy_options::recursive);
			}
		}
		catch (const std::exception& e)
		{
			OUTPUT_ERROR("Build error : {}", e.what());
			return false;
		}
		return true;
	}

	/// @brief
	/// @param buildDir
	/// @return
	bool ApplicationBuild::MakeAndroidStudioProject(const Path& buildDir)
	{
		Path projectDir = Project::GetInstance()->GetProjectPath().ParentPath();
		Path source = FileSystem::GetExecutablePath().ParentPath() / "Templates" / "AndroidStudio";
		Path destination = buildDir / "AndroidStudioProject";

		try
		{
			const auto copyOptions = std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing;

			std::filesystem::copy(source.GetString().CStr(), destination.GetString().CStr(), copyOptions);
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
		Path   jniLibsDirPath = installDir / "platforms" / "android" / "jniLibs";
		Path   engineDirPath = installDir / "cmake";
		String projectBuildType = "Application";

		engineDirPath.PortableSeparator();

		std::string cmakeArgs = fmt::format("\"-DHodEngine_DIR={}\", \"-DHOD_PROJECT_BUILD_TYPE={}\"", engineDirPath, projectBuildType);

		{
			Path   buildGradlePath = buildDir / "AndroidStudioProject" / "app" / "build.gradle.kts";
			String content;
			if (FileSystem::GetInstance()->ReadAllText(buildGradlePath, content) == false)
			{
				OUTPUT_ERROR("Build error : cannot open {}", buildGradlePath.GetString().CStr());
				return false;
			}

			auto replaceAll = [](String& str, const char* from, const char* to)
			{
				uint32_t fromLen = (uint32_t)strlen(from);
				uint32_t pos = 0;
				while ((pos = str.Find(from, pos)) != String::Npos)
				{
					str.Replace(pos, fromLen, to);
					pos += (uint32_t)strlen(to);
				}
			};

			dataDirPath.PortableSeparator();
			cmakeLists.PortableSeparator();
			externalJarDirPath.PortableSeparator();
			jniLibsDirPath.PortableSeparator();
			replaceAll(content, "[[PROJECT_GAME_DATAS]]", dataDirPath.GetString().CStr());
			replaceAll(content, "[[PROJECT_GAME_CMAKELIST]]", cmakeLists.GetString().CStr());
			replaceAll(content, "[[PROJECT_CMAKE_ARGS]]", cmakeArgs.c_str());
			replaceAll(content, "[[EXTERNAL_JAR_DIR]]", externalJarDirPath.GetString().CStr());
			replaceAll(content, "[[JNI_LIBS_DIR]]", jniLibsDirPath.GetString().CStr());

			if (FileSystem::GetInstance()->WriteAllText(buildGradlePath, content) == false)
			{
				OUTPUT_ERROR("Build error : cannot write {}", buildGradlePath.GetString().CStr());
				return false;
			}
		}

		{
			Path   manifestPath = buildDir / "AndroidStudioProject" / "app" / "src" / "main" / "AndroidManifest.xml";
			String content;
			if (FileSystem::GetInstance()->ReadAllText(manifestPath, content) == false)
			{
				OUTPUT_ERROR("Build error : cannot open {}", manifestPath.GetString().CStr());
				return false;
			}

			String                 projectRuntimeName = Project::GetRuntimeModuleName(Project::GetInstance()->GetName()); // The library the activity loads
			const std::string_view tag = "[[PROJECT_NAME]]";
			uint32_t               pos = 0;
			while ((pos = content.Find(tag, pos)) != String::Npos)
			{
				content.Replace(pos, static_cast<uint32_t>(tag.size()), projectRuntimeName);
				pos += projectRuntimeName.Length();
			}

			if (FileSystem::GetInstance()->WriteAllText(manifestPath, content) == false)
			{
				OUTPUT_ERROR("Build error : cannot write {}", manifestPath.GetString().CStr());
				return false;
			}
		}
		return true;
	}
}
