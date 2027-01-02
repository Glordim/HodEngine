#include "HodEngine/Window/Pch.hpp"
#include "HodEngine/Window/Android/AndroidDisplayManager.hpp"
#include "HodEngine/Window/Android/AndroidWindow.hpp"

#include <game-activity/GameActivity.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>

namespace hod::inline window
{
	_SingletonOverrideConstructor(AndroidDisplayManager) : DisplayManager()
	{

	}

	bool AndroidDisplayManager::Initialize(android_app* androidApp)
	{
		GameActivity_setWindowFlags(androidApp->activity, GAMEACTIVITY_FLAG_FULLSCREEN, 0);

		_androidApp = androidApp;

		_androidApp->userData = this;
		_androidApp->onAppCmd = AndroidDisplayManager::CommandHandleStatic;
		while (_androidApp->window == nullptr)
		{
			int                  timeout = 0; // non-blocking
			int                  events;
			android_poll_source* source;
			int                  result = ALooper_pollOnce(timeout, nullptr, &events, reinterpret_cast<void**>(&source));
			switch (result)
			{
				case ALOOPER_POLL_TIMEOUT: [[fallthrough]];
				case ALOOPER_POLL_WAKE:
					// No events occurred before the timeout or explicit wake. Stop checking for events.
					break;
				case ALOOPER_EVENT_ERROR: OUTPUT_ERROR("ALooper_pollOnce returned an error"); break;
				case ALOOPER_POLL_CALLBACK: break;
				default:
					if (source)
					{
						source->process(_androidApp, source);
					}
			}
		}

		_mainWindow = CreateMainWindow(_androidApp->window);

		return true;
	}

	void AndroidDisplayManager::CommandHandleStatic(android_app* androidApp, int32_t command)
	{
		static_cast<AndroidDisplayManager*>(androidApp->userData)->CommandHandle(command);
	}

	void AndroidDisplayManager::CommandHandle(int32_t command)
	{
		switch (command)
		{
			case APP_CMD_INIT_WINDOW:
				// A new window is created, associate a renderer with it. You may replace this with a
				// "game" class if that suits your needs. Remember to change all instances of userData
				// if you change the class here as a reinterpret_cast is dangerous this in the
				// android_main function and the APP_CMD_TERM_WINDOW handler case.
				break;
			case APP_CMD_TERM_WINDOW:
				// The window is being destroyed. Use this to clean up your userData to avoid leaking
				// resources.
				// TODO
				break;
			default: break;
		}
	}

	/// @brief 
	/// @param nativeWindow 
	/// @return 
	Window* AndroidDisplayManager::CreateMainWindow(ANativeWindow* nativeWindow)
	{
		_mainWindow = DefaultAllocator::GetInstance().New<AndroidWindow>(nativeWindow);
		return _mainWindow;
	}

	/// @brief
	void AndroidDisplayManager::Update()
	{
		while (true)
		{
			int                  events = 0;
			android_poll_source* source = nullptr;
			int                  result = ALooper_pollOnce(0, nullptr, &events, reinterpret_cast<void**>(&source));

			if (result == ALOOPER_POLL_TIMEOUT)
			{
				break; // Nothing left
			}

			if (result == ALOOPER_POLL_ERROR)
			{
				OUTPUT_ERROR("ALooper_pollOnce returned an error");
				break;
			}

			if (source != nullptr)
			{
				source->process(_androidApp, source);
			}

			if (_androidApp->destroyRequested)
			{
				static_cast<AndroidWindow*>(_mainWindow)->Close();
				break;
			}
		}
	}
}
