#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <stdint.h>

#include <HodEngine/Core/FileSystem/Path.hpp>

#include <HodEngine/Core/FileSystemWatcher/FileSystemWatcher.hpp>
#include <HodEngine/Core/Event.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Singleton.hpp>

#include "HodEngine/Editor/Plugins/PluginGraph.hpp"

namespace hod::inline gamesystems
{
	class ProjectSettings;
}

namespace hod::inline editor
{
	/// @brief
	class HOD_EDITOR_API Project
	{
		REFLECTED_CLASS_NO_VIRTUAL(Project)

		_Singleton(Project)

	public:
		/// @brief What a new project is made of (see NewProjectForm)
		struct CreateInfo
		{
			Path           _directory;       // The project folder: <destination>/<name>, its name is the project's
			Vector<String> _disabledPlugins; // As the project's _disabledPlugins (see PluginGraph::Resolve)
		};

	public:
		~Project();

		/// @brief The folder, the minimal sources of the runtime and editor modules, the project file. Not opened
		/// @return false (with an error) if the folder isn't a valid new project folder (see CheckNewProjectDirectory) or can't be written
		bool Create(const CreateInfo& createInfo);

		/// @brief Why name can't be a project's, empty if it can: its modules' targets, libraries and export macros are made of it (see
		/// GetRuntimeModuleName), it must be a C identifier, and neither a library of the engine's nor its macros (HOD_...)
		static String CheckName(const String& name);
		/// @brief The project's runtime module (see GetProjectPlugin): the project's name, as a plugin's base. Its folder
		/// (Code/<Name>), its CMake target (the game's executable in an application build), its library, its export macros (<NAME>_API)
		static String GetRuntimeModuleName(const String& projectName);
		/// @brief The project's editor module: <Name>Editor, as a plugin's
		static String GetEditorModuleName(const String& projectName);
		/// @brief Why directory can't be a new project folder (its name isn't valid, it's a file, a folder with something in it), empty if it can
		static String CheckNewProjectDirectory(const Path& directory);
		/// @brief The plugins of this editor (the manifests next to it, see hod_plugin_manifest), built, everything enabled
		/// @return false if some were left out (see PluginGraph::GetErrors)
		static bool BuildEngineModuleGraph(PluginGraph& moduleGraph);
		bool Open(const Path& projectPath);

		bool Load();
		bool Save();

		/// @brief Saved in its files of the project (see ProjectSettingsManager::Save), the versioned one checked out first if it changes and the version
		/// control needs it: by the Project Settings window, by what sets one (the asset browser's "Set as startup scene")
		/// @return false (with an error) if it can't be written
		bool SaveProjectSettings(const ProjectSettings& settings) const;

		const String GetName() const;

		const Path& GetProjectPath() const;
		const Path& GetSourceDirPath() const;
		const Path& GetAssetDirPath() const;
		const Path& GetResourceDirPath() const;
		const Path& GetCacheBuildDirPath() const;
		const Path& GetBuildDirPath() const;
		const Path& GetTmpDirPath() const;
		const Path& GetProjectSettingsDirPath() const;
		/// @brief The C++ sources of the runtime and editor modules (Code/<Name>, Code/<Name>Editor)
		const Path& GetCodeDirPath() const;

		bool HasRuntimeModule() const;
		bool CanLoadProjectModules();
		Path GetRuntimeModulePath() const;

		bool GenerateProjectCMakeLists() const;
		bool GenerateCMakePresets() const;
		/// @brief Cache/Generated/ProductSettings.cmake, the game's identity for its build (graved in its executable: hod_add_product_identity in
		/// HodEngineConfig.cmake), written again when it changes: as the project opens and when its ProductSettings are saved
		bool GenerateProductSettings() const;
		/// @brief Cache/Generated/BuildSettings.cmake, what its BuildSettings choose for its builds (hod_add_build_settings in HodEngineConfig.cmake), as
		/// GenerateProductSettings
		bool GenerateBuildSettings() const;
		bool ConfigureProjectModules() const;
		bool BuildProjectModules() const;

		/// @brief The plugins (see PluginGraph), resolved against the project's disabled ones when it is opened, the project's own last
		const PluginGraph&    GetPluginGraph() const;

		/// @brief The project's own plugin, last of the graph (see PluginGraph::AppendLast): its runtime module and its
		/// editor module (see HOD_STARTUP_MODULE), built from its sources in its build directory, loaded by the editor (see
		/// Editor::LoadProjectPlugin). Null if it couldn't be added (a plugin has the project's name)
		const PluginManifest* GetProjectPlugin() const;
		const Vector<String>& GetDisabledPlugins() const;

		/// @brief Saved in the project file (checked out first if the version control needs it). Taken into account when the project
		/// is opened again (see PluginsWindow): the plugin graph stays the one the project was opened with
		/// @return false (with an error) if the project file can't be written
		bool SetDisabledPlugins(const Vector<String>& disabledPlugins);

		/// @brief The plugins enabled when its modules were last built and not anymore: its code may use them (an enabled plugin is linked
		/// and its headers are there, nothing else declares what the code uses), the first suspects when its modules don't build anymore
		Vector<String> GetPluginsDisabledSinceLastBuild() const;

		bool CreateMinimalSourceForModule(const Path& directory);

		/// @brief Its runtime module or its editor module was rebuilt (their libraries changed): the editor reloads them. Not emitted
		/// yet: its watchers aren't updated
		Event<>& GetOnModulesRebuiltEvent() { return _onModulesRebuiltEvent; }

		/// @brief Its plugin's modules were (re)loaded by the editor (see Editor::ReloadModules), what they register is there
		Event<>& GetOnModulesReloadedEvent() { return _onModulesReloadedEvent; }

	private:
		static bool WriteModuleSourceFile(const Path& path, std::string_view templateContent, const String& moduleName, const String& macroPrefix);

		void ResolvePlugins();

		/// @brief Its ProductSettings given to the editor's ProductIdentity: the game run in it knows the project's identity, as the project opens
		/// and when they are saved
		void UpdateProductIdentity() const;

		/// @brief What the project's runtime module built for the editor links (see BuildProjectModules): its runtime modules, one per line
		Path   GetRuntimeModulesStampPath() const;
		String GetRuntimeModulesStamp() const;

		/// @brief The build of the engine the project's modules built for the editor were compiled against (see BuildProjectModules): a module
		/// compiled against other engine headers still loads, but its view of the engine's classes (their layout) may differ: it must be rebuilt
		Path          GetEngineStampPath() const;
		static String GetEngineStamp();

	private:
		Path _projectPath;
		Path _sourceDirPath;
		Path _assetDirPath;
		Path _resourceDirPath;
		Path _cacheBuildDirPath;
		Path _buildDirPath;
		Path _tmpDirPath;
		Path _projectSettingsDirPath; // Of the ProjectSettingsManager
		Path _codeDirPath;

		String _name;

		Vector<String> _disabledPlugins; // Names of the plugins the project doesn't use (see PluginGraph::Resolve)
		PluginGraph    _pluginGraph;

		Path _modulesDirectoryPath; // Where its runtime module and its editor module are built

		// Their library, as DynamicLibrary::Init takes it (no prefix, no extension, see DynamicLibrary::GetFilePath)
		Path              _runtimeModuleLibraryPath;
		FileSystemWatcher _runtimeModuleFileSystemWatcher;
		Path              _editorModuleLibraryPath;
		FileSystemWatcher _editorModuleFileSystemWatcher;

		Event<> _onModulesRebuiltEvent;
		Event<> _onModulesReloadedEvent;
	};
}
