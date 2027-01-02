#include "HodEngine/Window/Pch.hpp"
#include "HodEngine/Window/Android/AndroidWindow.hpp"

#include <android/native_window.h>

namespace hod::inline window
{
	/// @brief 
	/// @param nativeWindow 
	AndroidWindow::AndroidWindow(ANativeWindow* nativeWindow)
	: _nativeWindow(nativeWindow)
	{
		_width = static_cast<uint16_t>(ANativeWindow_getWidth(_nativeWindow));
		_height = static_cast<uint16_t>(ANativeWindow_getHeight(_nativeWindow));
	}

	/// @brief 
	/// @return 
	ANativeWindow* AndroidWindow::GetNativeWindow() const
	{
		return _nativeWindow;
	}

	/// @brief
	void AndroidWindow::Close()
	{
		CloseInternal();
	}
}
