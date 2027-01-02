#include "HodEngine/Application/Pch.hpp"
#include "HodEngine/Application/Application.hpp"
#include "HodEngine/Application/InitGuard.hpp"

#include "HodEngine/Core/FileSystem/FileSystem.hpp"

#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>
#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>
#include <HodEngine/GameSystems/Job/JobScheduler.hpp>
#include <HodEngine/GameSystems/ProductIdentity.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

#include <HodEngine/Core/ModuleHost.hpp>

#include "HodEngine/GameSystems/Resource/ResourceManager.hpp"
#include "HodEngine/Core/Time/SystemTime.hpp"

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>

#include <HodEngine/Game/StartupSettings.hpp>
#include <HodEngine/Game/World.hpp>

#if defined(HOD_APPLICATION_STATIC)
extern "C"
{
	// Generated in the application build (HodModules.generated.cpp): starts the runtime modules of the plugins the project enables, dependencies
	// first, then the project's runtime module
	bool HodStartRuntimeModules(hod::core::ModuleHost& host);
	// Generated in the application build too (ProductIdentity.generated.cpp, see hod_add_product_identity): the game's identity, graved in its
	// executable
	void HodFillProductIdentity(hod::gamesystems::ProductIdentity& identity);
}
#endif

namespace hod::inline application
{
#if defined(HOD_APPLICATION_STATIC)
	namespace
	{
		/// @brief The folder of the game's data (the resources, the project settings): Datas next to its executable, on Android the root of the APK's
		/// assets (see AndroidStudioTemplate/app/build.gradle.kts)
		Path GetDatasPath()
		{
	#if defined(PLATFORM_ANDROID)
			return Path();
	#else
			return FileSystem::GetExecutablePath().ParentPath() / "Datas";
	#endif
		}
	}
#endif

	bool Application::InitCore()
	{
		ThisThread::SetName("MainThread");

		FileSystemConfig config;
		ConfigureFileSystem(config);
	#if defined(PLATFORM_ANDROID)
		if (FileSystem::CreateInstance()->Init(config._assetManager) == false)
	#else
		if (FileSystem::CreateInstance()->Init() == false)
	#endif
		{
			return false;
		}
		return true;
	}

	bool Application::TerminateCore()
	{
		FileSystem::DestroyInstance();
		return true;
	}

	/// @brief The systems of the game, its identity among them (ProductIdentity): an application build's filled from its executable, never from a file,
	/// before its window and its renderer read it
	/// @return
	bool Application::InitGameSystems()
	{
		JobScheduler::CreateInstance();
		BackgroundScheduler::CreateInstance(); // Before the ResourceManager, which loads on its threads
		FrameSequencer::CreateInstance();
		ResourceManager::CreateInstance();
		ProjectSettingsManager::CreateInstance();
		ProductIdentity::CreateInstance();
#if defined(HOD_APPLICATION_STATIC)
		HodFillProductIdentity(*ProductIdentity::GetInstance());
#endif
		return true;
	}

	bool Application::TerminateGameSystems()
	{
		ProductIdentity::DestroyInstance();
		ProjectSettingsManager::DestroyInstance();
		ResourceManager::DestroyInstance();
		FrameSequencer::DestroyInstance();
		BackgroundScheduler::DestroyInstance();
		JobScheduler::DestroyInstance();
		return true;
	}

	/// @brief The project settings loaded (the modules may read theirs), then the startup of the runtime modules, in their order
	/// @return false if one failed: the ones started already are stopped
	bool Application::InitModules()
	{
		_runtimeModuleHost = DefaultAllocator::GetInstance().New<ModuleHost>();
#if defined(HOD_APPLICATION_STATIC)
		ProjectSettingsManager::GetInstance()->Load(GetDatasPath() / "ProjectSettings");
		if (HodStartRuntimeModules(*_runtimeModuleHost) == false)
		{
			DefaultAllocator::GetInstance().Delete(_runtimeModuleHost);
			_runtimeModuleHost = nullptr;
			return false;
		}
#endif
		return true;
	}

	/// @brief Each runtime module stopped, in the reverse order
	/// @return
	bool Application::TerminateModules()
	{
		DefaultAllocator::GetInstance().Delete(_runtimeModuleHost);
		_runtimeModuleHost = nullptr;
		return true;
	}

	/// @brief The world, playing, the resources read from Datas: its startup scene (StartupSettings) loaded in the background, added by the world's update
	/// once ready (World::LoadScene), the loop going on meanwhile (the window responsive, its first frames empty); failed, the application fails
	/// @return false without a startup scene
	bool Application::InitWorld()
	{
#if defined(HOD_APPLICATION_STATIC)
		ResourceManager::GetInstance()->SetResourceDirectory(GetDatasPath());

		const StartupSettings* startupSettings = StartupSettings::Get();
		if (startupSettings == nullptr || startupSettings->_scene.GetUid().IsValid() == false)
		{
			OUTPUT_ERROR("No startup scene: set one in the project settings (StartupSettings)");
			return false;
		}

		_world = DefaultAllocator::GetInstance().New<World>();
		_world->Init();
		_world->Play(); // Before its scene: started as it is added
		SceneLoad startupScene = _world->LoadScene(startupSettings->_scene);
		_startupSceneFailed = startupScene.OnFailed( // By the world's update: nothing to run, the loop stops
			[this]()
			{
				OUTPUT_ERROR("The startup scene couldn't be loaded: the application stops"); // After World::LoadScene's error, saying which
				Fail();
			});
#endif
		return true;
	}

	/// @brief Before the runtime modules shut down: the world's systems and components use them
	/// @return
	bool Application::TerminateWorld()
	{
		_startupSceneFailed.Disconnect();
		DefaultAllocator::GetInstance().Delete(_world);
		_world = nullptr;
		return true;
	}

	/// @brief
	/// @return
	bool Application::RunInternal()
	{
		InitGuard initGuard;

		if (!initGuard.Push([this]{ return InitCore(); },        [this]{ TerminateCore(); }))        return false;
		if (!initGuard.Push([this]{ return InitGameSystems(); }, [this]{ TerminateGameSystems(); })) return false;
		if (!initGuard.Push([this]{ return InitModules(); },     [this]{ TerminateModules(); }))     return false;
		if (!initGuard.Push([this]{ return InitWorld(); },       [this]{ TerminateWorld(); }))       return false;

		FrameSequencer* frameSequencer = FrameSequencer::GetInstance();

		constexpr double targetTimeStep = (1.0 / 60.0) * 1000.0;

		ResourceManager::GetInstance()->StartDeferringDeletions(); // See GraphicApplication::RunGraphicLoop

		SystemTime::TimeStamp last = SystemTime::Now();
		while (_shouldQuit == false)
		{
			JobScheduler::GetInstance()->CleanupCompleted();
			frameSequencer->EnqueueAndWaitJobs();
			ResourceManager::GetInstance()->EndFrame();

			SystemTime::TimeStamp now = SystemTime::Now();
			double                elapsedTime = SystemTime::ElapsedTimeInMilliseconds(last, now);
			last = now;

			double sleepTime = targetTimeStep - elapsedTime;
			if (sleepTime > 0.0)
			{
				ThisThread::Sleep(static_cast<uint32_t>(sleepTime));
			}
		}

		ResourceManager::GetInstance()->StopDeferringDeletions();

		return _failed == false;
	}

	/// @brief
	void Application::Quit()
	{
		_shouldQuit = true;
	}

	/// @brief
	void Application::Fail()
	{
		_failed = true; // Before: the loop sees it once it stops
		_shouldQuit = true;
	}
}
