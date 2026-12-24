#pragma once
#include "HodEngine/Application/Export.hpp"

#include <HodEngine/Game/SceneLoad.hpp>

#if defined(PLATFORM_ANDROID)
struct AAssetManager;
#endif

namespace hod::inline core
{
	class ModuleHost;
}

namespace hod::inline game
{
	class World;
}

namespace hod::inline application
{
	/// @brief
	class HOD_APPLICATION_API Application
	{
	public:
		virtual ~Application() = default;

		bool CheckIfGameSharedLibraryExist() const;

		void Quit();
		
		protected:
		
		virtual bool RunInternal();
		
		// Core
		struct FileSystemConfig
		{
			#if defined(PLATFORM_ANDROID)
			AAssetManager* _assetManager = nullptr;
			#endif
		};
		virtual void ConfigureFileSystem(FileSystemConfig& /*fileSystemConfig*/) {}
		
		bool InitCore();
		bool TerminateCore();
		
		// GameSystems
		bool InitGameSystems();
		bool TerminateGameSystems();
		
		// The game's runtime modules (see HOD_STARTUP_MODULE): the project settings are loaded, then they start in their order; stopped in reverse
		bool InitModules();
		bool TerminateModules();

		// Its world, playing, its startup scene (StartupSettings) loading, added by the world's update once ready (the runtime modules started already)
		bool InitWorld();
		bool TerminateWorld();

		/// @brief By the loop, each frame
		/// @return false once the startup scene couldn't be loaded (an error given): nothing to run, the loop stops and the application fails
		bool CheckStartupScene() const;

	protected:
		bool _shouldQuit = false;

		World*    _world = nullptr;
		SceneLoad _startupScene; // See InitWorld

		ModuleHost*        _runtimeModuleHost = nullptr;
	};
}
