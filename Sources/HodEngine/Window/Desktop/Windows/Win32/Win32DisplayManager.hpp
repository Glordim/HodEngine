#pragma once
#include "HodEngine/Window/Export.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#undef CreateWindow

#include "HodEngine/Core/Singleton.hpp"
#include "HodEngine/Window/Desktop/DesktopDisplayManager.hpp"
#include <HodEngine/Core/Thread/Thread.hpp>

namespace hod::inline window
{
	class HOD_WINDOW_API Win32DisplayManager : public DesktopDisplayManager
	{
		_SingletonOverride(Win32DisplayManager)

	public:
		// Its windows are Unicode ones (the W functions, whatever UNICODE says): their title and the text typed in UTF-16, every language
		static constexpr const wchar_t* _className = L"HodWin32Window";

	public:
		bool Initialize() override;
		void Update() override;
		void Terminate() override;

		Window* CreateWindow(bool hidden = false) override;
		void    DestroyWindow(Window* window) override;

		Vector<Monitor> GetMonitors() const override;

	protected:
		Cursor* CreateBuiltinCursor(BuiltinCursor builtinCursor) override;

	private:
		HINSTANCE _hInstance = NULL;
		ATOM      _class = INVALID_ATOM;

		Vector<Window*> _windows;
		Thread::Id      _mainThreadId;
	};
}
