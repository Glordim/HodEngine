#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Cooker/Cooker.hpp"

#include "HodEngine/Core/Memory/DefaultAllocator.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/ScopedGuard.hpp"
#include "HodEngine/Core/UID.hpp"

#include "HodEngine/Editor/Asset.hpp"
#include "HodEngine/Editor/AssetDatabase.hpp"
#include "HodEngine/Editor/Editor.hpp"
#include "HodEngine/Editor/Project.hpp"
#include "HodEngine/Editor/TaskTracker/TaskTracker.hpp"
#include "HodEngine/GameSystems/Resource/ResourceContainer.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"

#include <atomic>
#include <type_traits>
#include <utility>

namespace hod::inline editor
{
	namespace
	{
		struct PlatformEntry
		{
			Platform         value;
			std::string_view name;
		};

		// The name of the directory of a platform in the resource directory: the one CMake gives it (HOD_PLATFORM_NAME), which the ResourceManager
		// of the editor loads from (see Project), on file systems that tell the case apart too
		constexpr PlatformEntry platformEntries[] = {
			{Platform::Windows, "windows"}, {Platform::MacOs, "macos"}, {Platform::Linux, "linux"}, {Platform::Android, "android"}, {Platform::Ios, "ios"},
		};

		struct ConfigEntry
		{
			Config           value;
			std::string_view name;
		};

		constexpr ConfigEntry configEntries[] = {
			{Config::Development, "Development"},
			{Config::Shipping, "Shipping"},
		};

		struct LanguageVariant
		{
			uint32_t         value;
			std::string_view name;
		};

		constexpr size_t languageEntryCount = sizeof(ResourceVariant::LanguageEntries) / sizeof(ResourceVariant::LanguageEntries[0]);
	}

	std::string_view ToString(Config config)
	{
		for (const ConfigEntry& configEntry : configEntries)
		{
			if (configEntry.value == config)
			{
				return configEntry.name;
			}
		}
		return "";
	}

	std::string_view ToString(Platform platform)
	{
		for (const PlatformEntry& platformEntry : platformEntries)
		{
			if (platformEntry.value == platform)
			{
				return platformEntry.name;
			}
		}
		return "";
	}

	Path GetCookedDirPath(Platform platform, Config config)
	{
		return Project::GetInstance()->GetResourceDirPath() / ToString(platform) / ToString(config);
	}

	/// @brief The editor only runs on the desktop platforms
	/// @return
	Platform GetEditorPlatform()
	{
#if defined(PLATFORM_WINDOWS)
		return Platform::Windows;
#elif defined(PLATFORM_MACOS)
		return Platform::MacOs;
#elif defined(PLATFORM_LINUX)
		return Platform::Linux;
#else
	#error "The editor does not run on this platform"
#endif
	}

	void Cooker::SetCookerVersion(uint32_t cookerVersion)
	{
		_cookerVersion = cookerVersion;
	}

	void Cooker::ClearDataBlocks()
	{
		for (DataBlock* dataBlock : _dataBlocks)
		{
			DefaultAllocator::GetInstance().Delete(dataBlock);
		}
		_dataBlocks.Clear();
	}

	bool Cooker::Cook(const Path& path, uint32_t platforms, uint8_t configs, uint32_t languages, uint64_t taskId)
	{
		AssetDatabase::FileSystemMapping* fileSystemNode = AssetDatabase::GetInstance()->FindFileSystemMappingFromPath(path);
		if (fileSystemNode != nullptr && fileSystemNode->_asset != nullptr)
		{
			return Cook(*fileSystemNode->_asset, platforms, configs, languages, taskId);
		}
		else
		{
			OUTPUT_ERROR("Cooker::Cook: Unable to retrieve asset at path {}", path);
			return false;
		}
	}

	bool Cooker::Cook(const Asset& asset, uint32_t platforms, uint8_t configs, uint32_t languages, uint64_t taskId)
	{
		_taskId = taskId;
		Editor::GetInstance()->GetTaskTracker().UpdateTaskProgress(_taskId, 0.0f);
		Editor::GetInstance()->GetTaskTracker().UpdateTaskDescription(_taskId, "Opening asset");

		FileStream assetStream;
		if (assetStream.Open(asset.GetPath()) == false)
		{
			OUTPUT_ERROR("Cooker::Cook: Unable to open asset file '{}'", asset.GetPath());
			Editor::GetInstance()->GetTaskTracker().UpdateTaskStatus(taskId, TaskStatus::Failed);
			return false;
		}
		assetStream.Close();

		ClearDataBlocks();
		ScopedGuard cleanupDataBlocks = [&]() { ClearDataBlocks(); };
		_assetUid = asset.GetUid();
		_mandatoryDependencies.Clear();
		_softDependencies.Clear();

		Editor::GetInstance()->GetTaskTracker().UpdateTaskProgress(_taskId, 2.0f);
		Editor::GetInstance()->GetTaskTracker().UpdateTaskDescription(_taskId, "Creating tmp folder");
		// One per cook: the same asset may be cooked by several at once (the editor loading it, an application build), each removing its own
		static std::atomic<uint64_t> cookCount = 0;
		_tmpDir = Project::GetInstance()->GetTmpDirPath() / "Cook" / (asset.GetUid().ToString() + String::Format("_%llu", static_cast<unsigned long long>(cookCount++))).CStr();
		ScopedGuard cleanupTmp = [&]() { FileSystem::GetInstance()->RemoveAll(_tmpDir); };
		if (FileSystem::GetInstance()->CreateDirectories(_tmpDir) == false)
		{
			OUTPUT_ERROR("Importer::Import: Unable to create tmp dir '{}'", _tmpDir);
			Editor::GetInstance()->GetTaskTracker().UpdateTaskStatus(taskId, TaskStatus::Failed);
			return false;
		}

		Editor::GetInstance()->GetTaskTracker().UpdateTaskProgress(_taskId, 5.0f);
		Editor::GetInstance()->GetTaskTracker().UpdateTaskDescription(_taskId, "Processing asset");
		if (FillDataBlock(asset, platforms, configs, languages) == false)
		{
			Editor::GetInstance()->GetTaskTracker().UpdateTaskStatus(taskId, TaskStatus::Failed);
			return false;
		}

		for (DataBlock* dataBlock : _dataBlocks)
		{
			dataBlock->GetStream().Flush();
		}

		Editor::GetInstance()->GetTaskTracker().UpdateTaskDescription(_taskId, "Writing resource");
		Editor::GetInstance()->GetTaskTracker().UpdateTaskProgress(_taskId, 80.0f);

		for (const PlatformEntry& platformEntry : platformEntries)
		{
			uint32_t platformBit = std::to_underlying(platformEntry.value);
			if ((platforms & platformBit) == 0)
			{
				continue;
			}

			for (const ConfigEntry& configEntry : configEntries)
			{
				uint8_t configBit = std::to_underlying(configEntry.value);
				if ((configs & configBit) == 0)
				{
					continue;
				}

				// A resource whose data never varies per requested language (every relevant data block either
				// doesn't apply or fully covers the requested language mask) is written once, under
				// "Unlocalized", instead of once per language.
				bool languageInvariant = (languages == std::to_underlying(ResourceVariant::Language::All));
				if (languageInvariant)
				{
					for (DataBlock* dataBlock : _dataBlocks)
					{
						if ((dataBlock->GetPlatforms() & platformBit) == 0 || (dataBlock->GetConfigs() & configBit) == 0)
						{
							continue;
						}
						uint32_t overlap = dataBlock->GetLanguages() & languages;
						if (overlap != 0 && overlap != languages)
						{
							languageInvariant = false;
							break;
						}
					}
				}

				LanguageVariant languageVariants[languageEntryCount + 1];
				size_t languageVariantCount = 0;
				if (languageInvariant)
				{
					languageVariants[languageVariantCount++] = {languages, ResourceVariant::UnlocalizedName};
				}
				else
				{
					for (const ResourceVariant::LanguageEntry& languageEntry : ResourceVariant::LanguageEntries)
					{
						uint32_t languageBit = std::to_underlying(languageEntry.value);
						if ((languages & languageBit) != 0)
						{
							languageVariants[languageVariantCount++] = {languageBit, languageEntry.name};
						}
					}
				}

				for (size_t languageIndex = 0; languageIndex < languageVariantCount; ++languageIndex)
				{
					uint32_t         languageBit = languageVariants[languageIndex].value;
					std::string_view languageName = languageVariants[languageIndex].name;

					ResourceContainer resourceContainer;
					resourceContainer.SetType(asset.GetType());
					resourceContainer.SetCookerVersion(_cookerVersion);
					resourceContainer.SetAssetContentHash(asset.GetContentHash());
					resourceContainer.SetDependencies(_mandatoryDependencies, _softDependencies);

					bool hasDataBlock = false;
					for (DataBlock* dataBlock : _dataBlocks)
					{
						if ((dataBlock->GetPlatforms() & platformBit) != 0 && (dataBlock->GetConfigs() & configBit) != 0 && (dataBlock->GetLanguages() & languageBit) != 0)
						{
							resourceContainer.SetDataBlock(dataBlock->GetName(), dataBlock->GetStream(), dataBlock->GetCompressed());
							hasDataBlock = true;
						}
					}

					if (hasDataBlock == false)
					{
						continue;
					}

					Path destinationDir = GetCookedDirPath(platformEntry.value, configEntry.value) / Path(languageName);
					if (FileSystem::GetInstance()->CreateDirectories(destinationDir) == false)
					{
						OUTPUT_ERROR("Cooker::Cook: Unable to create resource dir '{}'", destinationDir);
						Editor::GetInstance()->GetTaskTracker().UpdateTaskStatus(taskId, TaskStatus::Failed);
						return false;
					}

					Path destinationPath = destinationDir / (asset.GetUid().ToString() + ".res").CStr();
					if (resourceContainer.Save(destinationPath, _tmpDir) == false)
					{
						Editor::GetInstance()->GetTaskTracker().UpdateTaskStatus(taskId, TaskStatus::Failed);
						return false;
					}
				}
			}
		}

		Editor::GetInstance()->GetTaskTracker().UpdateTaskStatus(taskId, TaskStatus::Succeeded);
		Editor::GetInstance()->GetTaskTracker().UpdateTaskProgress(_taskId, 100.0f);
		return true;
	}

	Stream& Cooker::AddDataBlockStream(std::string_view name, bool compressed, uint32_t platforms, uint8_t configs, uint32_t languages)
	{
		for (DataBlock* dataBlock : _dataBlocks)
		{
			if (dataBlock->GetName() == name && dataBlock->GetPlatforms() == platforms && dataBlock->GetConfigs() == configs && dataBlock->GetLanguages() == languages)
			{
				return dataBlock->GetStream();
			}
		}
		Path tmpFile = _tmpDir / (String(name) + "_" + String::Format("%u", _dataBlocks.Size()));
		_dataBlocks.PushBack(DefaultAllocator::GetInstance().New<DataBlock>(name, tmpFile, compressed, platforms, configs, languages));
		return _dataBlocks.Back()->GetStream();
	}

	/// @brief
	/// @param uid
	/// @param kind
	void Cooker::AddDependency(const UID& uid, DependencyKind kind)
	{
		if (uid.IsValid() == false || uid == _assetUid)
		{
			return;
		}
		auto find = [&uid](const Vector<UID>& uids)
		{
			for (uint32_t index = 0; index < uids.Size(); ++index)
			{
				if (uids[index] == uid)
				{
					return static_cast<int64_t>(index);
				}
			}
			return static_cast<int64_t>(-1);
		};
		if (find(_mandatoryDependencies) >= 0)
		{
			return;
		}
		const int64_t softIndex = find(_softDependencies);
		if (kind == DependencyKind::Soft)
		{
			if (softIndex < 0)
			{
				_softDependencies.PushBack(uid);
			}
			return;
		}
		if (softIndex >= 0)
		{
			_softDependencies.Erase(static_cast<uint32_t>(softIndex)); // Needed after all
		}
		_mandatoryDependencies.PushBack(uid);
	}

	/// @brief
	/// @param documentNode
	/// @param kind
	void Cooker::AddDependencies(const DocumentNode& documentNode, DependencyKind kind)
	{
		Vector<UID> uids;
		ResourceRefBase::CollectUids(documentNode, uids);
		for (const UID& uid : uids)
		{
			AddDependency(uid, kind);
		}
	}

	/// @brief
	/// @param references
	void Cooker::AddDependencies(const Vector<const ResourceRefBase*>& references)
	{
		for (const ResourceRefBase* reference : references)
		{
			AddDependency(reference->GetUid(), reference->IsMandatory() ? DependencyKind::Mandatory : DependencyKind::Soft);
		}
	}

	void Cooker::UpdateFillDataBlockProgress(float percent)
	{
		Editor::GetInstance()->GetTaskTracker().UpdateTaskProgress(_taskId, 5.0f + 75.0f * percent);
	}

	void Cooker::UpdateFillDataBlockDescription(std::string_view description)
	{
		Editor::GetInstance()->GetTaskTracker().UpdateTaskDescription(_taskId, description);
	}
}
