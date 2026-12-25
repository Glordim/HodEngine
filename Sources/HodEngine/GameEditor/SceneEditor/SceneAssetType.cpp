#include "HodEngine/GameEditor/Pch.hpp"
#include "HodEngine/GameEditor/SceneEditor/SceneAssetType.hpp"
#include "HodEngine/GameEditor/SceneEditor/SceneCooker.hpp"
#include "HodEngine/GameEditor/SceneEditor/SceneEditorTab.hpp"

#include "HodEngine/Editor/Asset.hpp"
#include "HodEngine/Editor/AssetDatabase.hpp"
#include "HodEngine/Editor/Editor.hpp"
#include "HodEngine/Editor/EditorRegistrar.hpp"
#include "HodEngine/Editor/Project.hpp"
#include "HodEngine/Editor/SharedWindows/AssetBrowserWindow.hpp"

#include <HodEngine/Game/SceneResource.hpp>
#include <HodEngine/Game/StartupSettings.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/UID.hpp>

namespace hod::inline editor
{
	/// @brief
	/// @return
	Cooker* SceneAssetType::CreateCooker() const
	{
		return DefaultAllocator::GetInstance().New<SceneCooker>();
	}

	/// @brief
	/// @return
	const ReflectionDescriptor* SceneAssetType::GetCookedResource() const
	{
		return &SceneResource::GetReflectionDescriptor();
	}

	/// @brief
	/// @param asset
	/// @return
	EditorTab* SceneAssetType::CreateEditorTab(std::shared_ptr<Asset> asset) const
	{
		return DefaultAllocator::GetInstance().New<SceneEditorTab>(asset);
	}

	/// @brief
	/// @return
	Texture* SceneAssetType::GetIcon() const
	{
		return Editor::GetInstance()->GetSceneTexture();
	}

	/// @brief
	/// @param registration
	void SceneAssetType::OnRegistered(EditorRegistrar& editorRegistrar)
	{
		// "Create/Scene": an empty one
		editorRegistrar.RegisterContextualMenuAction({
			.path = "Create/Scene",
			.group = "New",
			.available = +[](const AssetBrowserWindow::Context& context) { return context.selectedItems.Empty(); },
			.execute =
				+[](const AssetBrowserWindow::Context& context)
				{
					// Valid before it is first saved: a scene's content written already (a build cooks it, see SceneCooker)
					Path assetPath = AssetDatabase::GenerateUniqueAssetPath(context.currentDirectory / GetFileName("NewScene"));
					if (SceneEditorTab::CreateEmptyScene(assetPath) == false)
					{
						OUTPUT_ERROR("Can't write the scene {}", assetPath);
						return;
					}

					context.assetBrowserWindow.Rename(assetPath);
				},
		});

		// "Set as startup scene" of the project (StartupSettings)
		editorRegistrar.RegisterContextualMenuAction({
			.path = "Set as startup scene",
			.group = "",
			.available =
				+[](const AssetBrowserWindow::Context& context)
				{
					if (context.selectedItems.Size() == 1)
					{
						AssetDatabase::FileSystemMapping* asset = AssetDatabase::GetInstance()->FindFileSystemMappingFromPath(context.selectedItems[0]);
						if (asset != nullptr && asset->_asset != nullptr)
						{
							return asset->_asset->GetType() == SceneAssetType::GetHash();
						}
					}
					return false;
				},
			.execute =
				+[](const AssetBrowserWindow::Context& context)
				{
					AssetDatabase::FileSystemMapping* asset = AssetDatabase::GetInstance()->FindFileSystemMappingFromPath(context.selectedItems[0]);
					StartupSettings*                  startupSettings = ProjectSettingsManager::GetInstance()->Get<StartupSettings>();
					if (asset != nullptr && asset->_asset != nullptr && startupSettings != nullptr)
					{
						startupSettings->_scene.SetUid(asset->_asset->GetUid());
						Project::GetInstance()->SaveProjectSettings(*startupSettings);
					}
				},
		});
	}
}
