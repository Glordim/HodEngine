#pragma once
#include "HodEngine/Application/Export.hpp"

#include <HodEngine/Core/Event.hpp>

#include <atomic>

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

		/// @brief Its loop stops at the end of the frame, from any thread (the gameplay's: a menu's button)
		void Quit();
		/// @brief Quit, the application failing (its Run returning false): what can't go on (its startup scene that couldn't be loaded). The
		/// reason is the caller's to give
		void Fail();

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

	protected:
		std::atomic<bool> _shouldQuit = false; // Read by the loop
		std::atomic<bool> _failed = false;     // See Fail

		World*          _world = nullptr;
		EventConnection _startupSceneFailed; // See InitWorld

		ModuleHost*        _runtimeModuleHost = nullptr;
	};
}
