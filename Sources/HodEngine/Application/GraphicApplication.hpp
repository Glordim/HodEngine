#pragma once
#include "HodEngine/Application/Export.hpp"

#include "HodEngine/Application/Application.hpp"

#include "HodEngine/Window/DisplayManager.hpp"
#include <stdint.h>

#if defined(PLATFORM_ANDROID)
struct android_app;
#endif

namespace hod::inline window
{
	class Window;
}

namespace hod::inline application
{
	/// @brief
	class HOD_APPLICATION_API GraphicApplication : public Application
	{
	protected:
		bool RunInternal() override;

		struct DisplayManagerConfig
		{
			#if defined(PLATFORM_ANDROID)
			android_app* _androidApp = nullptr;
			#endif
		};
		virtual void ConfigureDisplayManager(DisplayManagerConfig& /*displayManagerConfig*/) {}
		bool InitWindow();
		bool TerminateWindow();

		bool InitInput();
		bool TerminateInput();

		struct RendererConfig
		{
			bool _rhiValidationLayers = false; // The graphics API's validation (RhiDevice::InitInfo::_validationLayers): as the game's build says (its BuildSettings), off for the editor
		};

		virtual void ConfigureRenderer(RendererConfig& /*rendererConfig*/) {}

		bool InitRenderer();
		bool TerminateRenderer();

#if !defined(HOD_SHIPPING) // ImGui in every config but Shipping, where it isn't linked
		bool InitImGui();
		bool TerminateImGui();
#endif


		bool RunGraphicLoop();

	private:
		static int EngineLoopEntry(void* data);
		int        EngineLoop();

	protected:
		Window* _window = nullptr;
	};
}
