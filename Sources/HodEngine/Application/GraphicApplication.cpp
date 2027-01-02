#include "HodEngine/Application/Pch.hpp"
#include "HodEngine/Application/GraphicApplication.hpp"
#include "HodEngine/Application/InitGuard.hpp"

#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>
#include <HodEngine/Renderer/Renderer.hpp>
#include <HodEngine/RHI/RhiDevice.hpp>

#include <HodEngine/Window/PlatformDisplayManager.hpp>
#include <HodEngine/Window/PlatformWindow.hpp>


#include <HodEngine/Input/InputManager.hpp>

#if !defined(HOD_SHIPPING) // ImGui in every config but Shipping, where it isn't linked
#include <HodEngine/ImGui/ImGuiManager.hpp>
#endif


#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>
#include <HodEngine/GameSystems/Job/JobScheduler.hpp>
#include <HodEngine/GameSystems/ProductIdentity.hpp>
#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>

#include "HodEngine/Window/Window.hpp"

#include <HodEngine/Core/Profiler.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>

#if defined(HOD_APPLICATION_STATIC)
extern "C"
{
	// Generated in the application build (BuildSettings.generated.cpp, see hod_add_build_settings): what the project's BuildSettings choose
	bool HodAreRhiValidationLayersEnabled();
}
#endif

namespace hod::inline application
{
	bool GraphicApplication::RunInternal()
	{
		InitGuard initGuard;

		if (!initGuard.Push([this]{ return InitCore(); },        [this]{ TerminateCore(); }))        return false;
		if (!initGuard.Push([this]{ return InitGameSystems(); }, [this]{ TerminateGameSystems(); })) return false;
		if (!initGuard.Push([this]{ return InitWindow(); },      [this]{ TerminateWindow(); }))      return false;
		if (!initGuard.Push([this]{ return InitInput(); },       [this]{ TerminateInput(); }))       return false;
		if (!initGuard.Push([this]{ return InitRenderer(); },    [this]{ TerminateRenderer(); }))    return false;
#if !defined(HOD_SHIPPING)
		if (!initGuard.Push([this]{ return InitImGui(); },       [this]{ TerminateImGui(); }))       return false;
#endif
		if (!initGuard.Push([this]{ return InitModules(); },     [this]{ TerminateModules(); }))     return false;
		if (!initGuard.Push([this]{ return InitWorld(); },       [this]{ TerminateWorld(); }))       return false;

		return RunGraphicLoop();
	}

	/// @brief The display manager and its main window, made as the game's (ProductIdentity: its title, its app id; the editor's, without a project
	/// yet, the engine's)
	/// @return
	bool GraphicApplication::InitWindow()
	{
		DisplayManagerConfig config;
		ConfigureDisplayManager(config);

		PlatformDisplayManager* platformDisplayManager = PlatformDisplayManager::CreateInstance();
		if (const ProductIdentity* productIdentity = ProductIdentity::GetInstance(); productIdentity != nullptr)
		{
			platformDisplayManager->SetApplicationIdentity(productIdentity->_name, productIdentity->_identifier); // Before Initialize makes its windows
		}
#if defined(PLATFORM_ANDROID)
		if (platformDisplayManager->Initialize(config._androidApp) == false)
#else
		if (platformDisplayManager->Initialize() == false)
#endif
		{
			return false;
		}

		_window = platformDisplayManager->GetMainWindow();
		return true;
	}
	
	bool GraphicApplication::TerminateWindow()
	{
		DefaultAllocator::GetInstance().Delete(_window);
		PlatformDisplayManager::DestroyInstance();
		return true;
	}

	bool GraphicApplication::InitInput()
	{
		if (InputManager::CreateInstance()->Initialize() == false)
		{
			return false;
		}
		return true;
	}

	bool GraphicApplication::TerminateInput()
	{
		InputManager::DestroyInstance();
		return true;
	}

	bool GraphicApplication::InitRenderer()
	{
		RendererConfig config;
#if defined(HOD_APPLICATION_STATIC)
		config._rhiValidationLayers = HodAreRhiValidationLayersEnabled();
#endif
		ConfigureRenderer(config);

		RhiDevice::InitInfo initInfo;
		initInfo._validationLayers = config._rhiValidationLayers;
		if (const ProductIdentity* productIdentity = ProductIdentity::GetInstance(); productIdentity != nullptr) // The game, as the graphics API may know it
		{
			initInfo._applicationName = productIdentity->_name;
			initInfo._applicationMajorVersion = productIdentity->_majorVersion;
			initInfo._applicationMinorVersion = productIdentity->_minorVersion;
			initInfo._applicationPatchVersion = productIdentity->_patchVersion;
		}

		Renderer::CreateInstance();
		if (Renderer::GetInstance()->Init(initInfo) == false)
		{
			return false;
		}

		PresentationSurface* presentationSurface = RhiDevice::GetInstance()->CreatePresentationSurface(_window);
		if (presentationSurface == nullptr)
		{
			return false;
		}
		Renderer::GetInstance()->SetMainPresentationSurface(presentationSurface);
		return true;
	}

	bool GraphicApplication::TerminateRenderer()
	{
		Renderer::GetInstance()->Clear();
		Renderer::DestroyInstance();
		return true;
	}

#if !defined(HOD_SHIPPING)
	bool GraphicApplication::InitImGui()
	{
		if (ImGuiManager::CreateInstance()->Init(_window) == false)
		{
			return false;
		}
		return true;
	}

	bool GraphicApplication::TerminateImGui()
	{
		ImGuiManager::DestroyInstance();
		return true;
	}
#endif

	bool GraphicApplication::RunGraphicLoop()
	{
		JobScheduler::GetInstance()->Init();
		FrameSequencer* frameSequencer = FrameSequencer::GetInstance();
		DisplayManager::GetInstance()->SetThreadId(0);

		// While the frames are made, the resources released wait for the end of theirs: what it recorded points to what they own
		ResourceManager::GetInstance()->StartDeferringDeletions();

		bool firstFrame = true;
		while (_shouldQuit == false)
		{
			PROFILER_BEGIN_EVENT("Frame");

			Renderer::GetInstance()->AcquireNextFrame();

			DisplayManager::GetInstance()->Update();
			if (_window->IsClose())
			{
				Quit();
				break;
			}

			JobScheduler::GetInstance()->CleanupCompleted();
			frameSequencer->EnqueueAndWaitJobs();

			Renderer::GetInstance()->Render();
			ResourceManager::GetInstance()->EndFrame(); // Once executed: what the frame recorded points to what the resources own

#if defined(PLATFORM_WINDOWS) || defined(PLATFORM_MACOS) || defined(PLATFORM_LINUX)
			// The main window is created hidden, show it once it has content (if the app didn't already); not when it stops (failed in the first
			// frame: never seen)
			if (firstFrame && _shouldQuit == false)
			{
				firstFrame = false;
				static_cast<DesktopWindow*>(_window)->SetVisible(true);
			}
#endif

			PROFILER_END_EVENT();
		}

		RhiDevice::GetInstance()->WaitIdle();

		// Shutting down: each step frees at once what it releases, what it needs still there (the renderer, the modules' services)
		ResourceManager::GetInstance()->StopDeferringDeletions();

		return _failed == false;
	}
}
