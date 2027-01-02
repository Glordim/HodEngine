#pragma once
#include "HodEngine/Window/Export.hpp"

#include "HodEngine/Window/DisplayManager.hpp"

struct ANativeWindow;
struct android_app;

namespace hod::inline window
{
	class Window;

	class HOD_WINDOW_API AndroidDisplayManager : public DisplayManager
	{
		_SingletonOverride(AndroidDisplayManager)

	public:

		bool    Initialize() override { return false; };
		bool    Initialize(android_app* androidApp);
		/// @brief Handles the events of the system received since its last call, without waiting; the main window closed once the activity is destroyed
		void    Update() override;
		void    Terminate() override {}

		Window* CreateMainWindow(ANativeWindow* nativeWindow);

		android_app* GetAndroidApp() const { return _androidApp; }

	private:
		static void CommandHandleStatic(android_app* androidApp, int32_t command);
		void        CommandHandle(int32_t command);

	private:
		android_app* _androidApp = nullptr;
	};
}
