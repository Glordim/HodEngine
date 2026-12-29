#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <cstdint>
#include <stdint.h>
#include <string_view>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Event.hpp>
#include <HodEngine/Core/ModuleHost.hpp>
#include <HodEngine/Core/Singleton.hpp>

#include <HodEngine/Core/FileSystem/Path.hpp>

#include "HodEngine/Editor/AssetDatabase.hpp"
#include "HodEngine/Editor/Build/ApplicationBuild.hpp"
#include "HodEngine/Editor/Build/BuildWindow.hpp"
#include "HodEngine/Editor/Build/ProjectModulesBuild.hpp"
#include "HodEngine/Editor/FpsCounter.hpp"
#include "HodEngine/Editor/Project.hpp"

namespace hod::inline core
{
	class ArgumentParser;
}

namespace hod::inline game
{
	class Actor;
	class Entity;
}

namespace hod::inline rhi
{
	class Texture;
}

namespace hod::inline gamesystems
{
	class BackgroundJob;
}

namespace hod::inline editor
{
	class MainBar;
	class Project;
	class Asset;
	class EditorTab;
	class AssetBrowserWindow;
	class TaskTrackerWindow;
	class TaskTracker;

	/// @brief
	class HOD_EDITOR_API Editor
	{
		_Singleton(Editor)

	public:
		~Editor();

	public:
		bool Init(const ArgumentParser& argumentParser);

		/// @brief Creates the project, then opens it
		/// @param versionControl A provider's name: its workspace is created on the first connection (see
		/// VersionControl::RequestWorkspaceCreation). Empty: none chosen (the automatic choice applies)
		bool CreateProject(const Project::CreateInfo& createInfo, std::string_view versionControl);
		bool OpenProject(const Path& path);

		bool LoadEditor();

		bool Save();

		void OpenImportDialog(const Path& path);
		void Import(const Path& sourceFilePath, const Path& destinationDirPath);
		void Import(const Vector<Path>& sourceFilePaths, const Path& destinationDirPath);

		void Cook(const Path& asset);

		/// @brief The application built in the background for one platform in one config (ApplicationBuild, a task of the TaskTracker), its window
		/// opened (see DrawApplicationBuild). Not while another build goes on (see IsBuilding)
		void Build(Platform platform, Config config);

		template<typename _EditorTabType_>
		_EditorTabType_* OpenAsset(std::shared_ptr<Asset> asset);
		EditorTab*       OpenAsset(std::shared_ptr<Asset> asset);

		template<typename _EditorTabType_>
		_EditorTabType_* OpenEditorTab();

		/// @brief By the editor modules when they unload: closes the tabs of the assets of this type (AssetType::CreateEditorTab), their
		/// code goes with the module (unsaved changes are lost; a reload of the modules closed the ones with undo first, see ReloadModules)
		void CloseEditorTabsOf(uint64_t assetType);

		void PingAsset(std::shared_ptr<Asset> asset);

		const Vector<EditorTab*>& GetEditorTabs() const
		{
			return _editorTabs;
		}
		// The tab shown in the tab bar, nullptr if none
		EditorTab* GetSelectedEditorTab() const;

		Texture* GetHodTexture() const
		{
			return _hodTexture;
		}

		Texture* GetFolderTexture() const
		{
			return _folderTexture;
		}

		Texture* GetSceneTexture() const
		{
			return _sceneTexture;
		}

		Texture* GetPrefabTexture() const
		{
			return _prefabTexture;
		}

		Texture* GetMaterialTexture() const
		{
			return _materialTexture;
		}

		Texture* GetFontTexture() const
		{
			return _fontTexture;
		}

		Texture* GetAudioTexture() const
		{
			return _audioTexture;
		}

		Texture* GetDataItemTexture() const
		{
			return _dataItemTexture;
		}

		Texture* GetDataTableTexture() const
		{
			return _dataTableTexture;
		}

		/// @brief 2x2 transparency checker (Nearest + Repeat), CheckerPrimaryGrey in its top-left texel
		Texture* GetCheckerTexture() const
		{
			return _checkerTexture;
		}

		/// @brief Grey levels of the transparency checker, shared by GetCheckerTexture() and the baked thumbnail backgrounds
		static constexpr uint8_t CheckerPrimaryGrey = 71;
		static constexpr uint8_t CheckerSecondaryGrey = 102;

		TaskTracker& GetTaskTracker()
		{
			return *_taskTracker;
		}

		/// @brief Closes the editor, then starts it again on the project once this one is gone (see PluginsWindow)
		void Restart();

		/// @brief A tab has changes not saved
		bool HasDirtyTabs() const;

		/// @brief One of its runtime modules couldn't be loaded or started (see LoadRuntimeModules): its editor module isn't loaded
		bool HasPluginFailed(const String& name) const;

	private:
		bool AddProjectInRecentProject(const Path& path) const;

		/// @brief The runtime modules of the project's enabled plugins (see Project::GetPluginGraph): loaded, started. Not the project's
		/// own (built later, see LoadProjectPlugin)
		bool LoadRuntimeModules();
		void UnloadRuntimeModules();

		/// @brief The plugin's runtime modules, in its order, after the ones loaded already: all, or none (the ones started undone)
		/// @return false (with an error) if one couldn't be loaded or started
		bool LoadPluginRuntimeModules(const PluginManifest& manifest);

		/// @brief The editor modules of the project's enabled plugins, in the plugins' order. Not the project's own (see LoadProjectPlugin)
		bool LoadEditorModules();
		bool UnloadEditorModules();

		/// @brief The project's own plugin (see Project::GetProjectPlugin), once built: its runtime module after the engine's, its
		/// editor module (optional: its failure is logged) after the editor modules. Last of each host: stopped alone (rebuilt, Hot Reload)
		/// @return false (with an error) if its runtime module couldn't be loaded or started: the project can't be opened
		bool LoadProjectPlugin();
		/// @brief Its editor module, then its runtime module, while the engine's stay
		void UnloadProjectPlugin();

		/// @brief The project's plugin unloaded then loaded again, then Project's OnModulesReloaded. What uses their code first: the
		/// imports and cooks done (see WaitForJobs), the asset tabs that may hold it (with undo: the game's data) deleted, opened again
		/// once it is back with their changes not saved (see EditorTab::PrepareReopen), the loads canceled and the released resources
		/// deleted (see UnloadProjectPlugin)
		/// @param editorModules The engine's editor modules too (Hot Reload): every asset tab then, their types go with them. Not while
		/// one has changes it can't keep (see FindTabsLosingChangesOnHotReload): they would be lost
		/// @return false (with an error) if the project's runtime module couldn't be loaded or started
		bool ReloadModules(bool editorModules);
		/// @brief The reload asked for (Hot Reload, the project's modules rebuilt), at the start of a frame: what the previous one drew is
		/// rendered, nothing of this one drawn yet with what goes. Not while the application is built: it cooks with their cookers, the reload waits
		void ProcessReloadRequests();
		/// @brief The asset tabs with changes not saved and no undo (see EditorTab::HasUndo): Hot Reload would lose them
		Vector<EditorTab*> FindTabsLosingChangesOnHotReload();
		/// @brief Hot Reload: the project's modules built first, in the background (ProjectModulesBuild, a task of the TaskTracker), then reloaded with
		/// the editor modules once they are (see ProcessReloadRequests); not built, nothing reloaded, the build's window shown (see DrawHotReloadBuild)
		void               StartHotReload();
		/// @brief Hot Reload's build or the application's goes on: one at a time, they write the same CMakeLists (see Project::GenerateProjectCMakeLists)
		bool               IsBuilding() const;
		/// @brief By the show button of a build's task: its window, the tasks panel closed (what it shows moves there)
		void               ShowBuildWindow(BuildWindow& buildWindow);
		/// @brief The floating windows of the bottom bar, one at a time: shown and focused, the other one hidden (without editor tab, the
		/// asset browser stays drawn: it is all there is to show)
		void ShowFloatingAssetBrowser();
		void ShowFloatingTaskTracker();
		/// @brief Once they are drawn, as popups: a mouse button pressed elsewhere than on them or on their button (it toggles them), Escape
		/// while they have the focus. Not while a popup is open: the press is its. The tasks panel also once it has no task left
		void CloseFloatingWindows(bool assetBrowserButtonHovered, bool tasksButtonHovered);
		/// @brief The window of Hot Reload's build (see BuildWindow): opened once it failed, closed once it builds, by its task meanwhile
		void               DrawHotReloadBuild();
		/// @brief The window of the application's build (see BuildWindow): opened as it starts, again if it failed once closed, by its task meanwhile
		void               DrawApplicationBuild();

		/// @brief Until the imports and cooks are over: their code is the modules' (importers, cookers), they use the database
		/// @param cancelQueued Those not started canceled (the editor closes), otherwise run now by this thread (a reload)
		void WaitForJobs(bool cancelQueued);
		/// @brief Each frame, those done deleted
		void DeleteDoneJobs();

		/// @brief Where the plugin's module is (see PluginManifest::_modulesDirectory), as ModuleHost::Load takes it
		static Path GetModulePath(const PluginManifest& manifest, const String& module);

	private:
		EventListener _projectListener; // Its modules reloaded, rebuilt

		// The editor modules of the project's plugins (see HOD_STARTUP_MODULE), in their order, undone before they unload
		ModuleHost _editorModuleHost;

		// The runtime modules of the project's plugins (see HOD_STARTUP_MODULE), for the editor's life
		ModuleHost*              _runtimeModuleHost = nullptr;
		Vector<String>           _failedPlugins; // One of whose runtime modules couldn't be loaded or started: their editor module isn't loaded
		bool                     _modulesLoaded = false;

		// The project's plugin's modules, last of their host while loaded (see LoadProjectPlugin)
		uint32_t _projectRuntimeModuleCount = 0;
		uint32_t _projectEditorModuleCount = 0;

		// Done at the start of the next frame (see ProcessReloadRequests)
		bool _hotReloadRequested = false;
		bool _projectReloadRequested = false;

		// Hot Reload's build (see StartHotReload)
		ProjectModulesBuild _hotReloadBuild;
		bool                _hotReloadBuilding = false; // Pushed, its end not seen yet (see ProcessReloadRequests)
		BuildWindow         _hotReloadBuildWindow {"Hot Reload###HotReloadBuild"};

		// The application's build, the last one (see Build), deleted when another one starts
		ApplicationBuild* _applicationBuild = nullptr;
		bool              _applicationBuilding = false; // Started, its end not seen yet (see DrawApplicationBuild)
		BuildWindow       _applicationBuildWindow {"Build###ApplicationBuild"};

		// The imports and cooks pushed (see Import, Cook), deleted once done (see DeleteDoneJobs, WaitForJobs)
		Vector<BackgroundJob*> _jobs;

		bool _restartRequested = false;
		Path _restartProjectPath;

		Vector<EditorTab*>                                                            _editorTabs;

		Texture* _hodTexture = nullptr;
		Texture* _folderTexture = nullptr;
		Texture* _sceneTexture = nullptr;
		Texture* _prefabTexture = nullptr;
		Texture* _materialTexture = nullptr;
		Texture* _fontTexture = nullptr;
		Texture* _audioTexture = nullptr;
		Texture* _dataItemTexture = nullptr;
		Texture* _dataTableTexture = nullptr;
		Texture* _checkerTexture = nullptr;

		FpsCounter _fpsCounter;

		bool                _showFloatingAssetBrowser = false;
		bool                _focusFloatingAssetBrowserWindow = false;
		float               _floatingAssetBrowserWindowPos = 0.0f;
		AssetBrowserWindow* _floatingAssetBrowserWindow = nullptr;

		bool               _showFloatingTaskTracker = false;
		bool               _focusFloatingTaskTrackerWindow = false;
		float              _floatingTaskTrackerWindowPos = 0.0f;
		TaskTrackerWindow* _floatingTaskTrackerWindow = nullptr;

		TaskTracker* _taskTracker = nullptr;
	};

	template<typename _EditorTabType_>
	_EditorTabType_* Editor::OpenAsset(std::shared_ptr<Asset> asset)
	{
		return static_cast<_EditorTabType_*>(OpenAsset(asset)); // todo check cast compat ?
	}

	template<typename _EditorTabType_>
	_EditorTabType_* Editor::OpenEditorTab()
	{
		_EditorTabType_* editorTab = DefaultAllocator::GetInstance().New<_EditorTabType_>(nullptr);
		_editorTabs.push_back(editorTab);
		return editorTab;
	}
}
