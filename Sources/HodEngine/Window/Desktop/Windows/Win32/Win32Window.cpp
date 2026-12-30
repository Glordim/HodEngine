#include "HodEngine/Window/Pch.hpp"
#include "HodEngine/Core/Memory/DefaultAllocator.hpp"
#include "HodEngine/Core/StringConversion.hpp"
#include "HodEngine/Window/Desktop/Windows/Win32/Win32Cursor.hpp"
#include "HodEngine/Window/Desktop/Windows/Win32/Win32DisplayManager.hpp"
#include "HodEngine/Window/Desktop/Windows/Win32/Win32Window.hpp"

#include "HodEngine/Core/String.hpp"

#include <HodEngine/Core/Assert.hpp>
#include <HodEngine/Core/OS.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/Profiler.hpp>

#include <cstdlib>

#include <dwmapi.h>
#include <windowsx.h>

#pragma comment(lib, "Dwmapi.lib")

namespace hod::inline window
{
	/// @brief Thickness of the (invisible) resize frame, also the overflow of a maximized window beyond the monitor
	/// @param hWnd
	/// @return
	static int GetResizeFrameThickness(HWND hWnd)
	{
		UINT dpi = ::GetDpiForWindow(hWnd);
		return ::GetSystemMetricsForDpi(SM_CXFRAME, dpi) + ::GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
	}

	/// @brief
	/// @param hWnd
	/// @param msg
	/// @param wParam
	/// @param lParam
	/// @return
	LRESULT Win32Window::WindowProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		Win32Window* win32Window = reinterpret_cast<Win32Window*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
		if (win32Window == nullptr)
		{
			return ::DefWindowProcW(hWnd, msg, wParam, lParam);
		}
		return win32Window->InternalWindowProc(msg, wParam, lParam);
	}

	/// @brief
	/// @param msg
	/// @param wParam
	/// @param lParam
	/// @return
	LRESULT Win32Window::InternalWindowProc(UINT msg, WPARAM wParam, LPARAM lParam)
	{
		PROFILER_SCOPED_EVENT_WITH_PARAM("Win32Window::InternalWindowProc", fmt::format("msg = {}", msg).c_str())

		if (msg == WM_SETCURSOR)
		{
			if (LOWORD(lParam) == HTCLIENT)
			{
				::SetCursor(static_cast<Win32Cursor*>(GetCursor())->GetCursorHandle());
				return 1;
			}
			return ::DefWindowProcW(_hWnd, msg, wParam, lParam);
		}
		else if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
		{
			UINT scancode = (lParam >> 16) & 0xFF;
			scancode |= ((lParam >> 24) & 1) << 8;
			EmitKeyPressed(WindowsScanCodeToScanCode(scancode), WindowsVirtualKeyToKey(wParam));
			return 0;
		}
		else if (msg == WM_KEYUP || msg == WM_SYSKEYUP)
		{
			UINT scancode = (lParam >> 16) & 0xFF;
			scancode |= ((lParam >> 24) & 1) << 8;
			EmitKeyReleased(WindowsScanCodeToScanCode(scancode), WindowsVirtualKeyToKey(wParam));
			return 0;
		}
		else if (msg == WM_CHAR) // A UTF-16 code unit: a pair of surrogates in two messages (an emoji)
		{
			uint32_t codePoint = 0;
			if (_charDecoder.Decode(static_cast<uint16_t>(wParam), codePoint))
			{
				EmitChar(codePoint);
			}
			return 0;
		}
		else if (msg == WM_LBUTTONDOWN)
		{
			OnMouseButtonDown(MouseButton::Left);
			return 0;
		}
		else if (msg == WM_LBUTTONUP)
		{
			OnMouseButtonUp(MouseButton::Left);
			return 0;
		}
		else if (msg == WM_RBUTTONDOWN)
		{
			OnMouseButtonDown(MouseButton::Right);
			return 0;
		}
		else if (msg == WM_RBUTTONUP)
		{
			OnMouseButtonUp(MouseButton::Right);
			return 0;
		}
		else if (msg == WM_MBUTTONDOWN)
		{
			OnMouseButtonDown(MouseButton::Middle);
			return 0;
		}
		else if (msg == WM_MBUTTONUP)
		{
			OnMouseButtonUp(MouseButton::Middle);
			return 0;
		}
		else if (msg == WM_XBUTTONDOWN)
		{
			WORD xbtn = HIWORD(wParam);
			if (xbtn == XBUTTON1)
			{
				OnMouseButtonDown(MouseButton::Backward);
			}
			else
			{
				OnMouseButtonDown(MouseButton::Forward);
			}
			return 0;
		}
		else if (msg == WM_XBUTTONUP)
		{
			WORD xbtn = HIWORD(wParam);
			if (xbtn == XBUTTON1)
			{
				OnMouseButtonUp(MouseButton::Backward);
			}
			else
			{
				OnMouseButtonUp(MouseButton::Forward);
			}
			return 0;
		}
		else if (msg == WM_MOUSEMOVE)
		{
			int x = GET_X_LPARAM(lParam);
			int y = GET_Y_LPARAM(lParam);

			SetMousePosition(Vector2(x, y));

			EmitMouseMoved(x, y);
			return 0;
		}
		else if (msg == WM_MOUSEWHEEL)
		{
			int   delta = GET_WHEEL_DELTA_WPARAM(wParam);
			float scroll = (float)delta / (float)WHEEL_DELTA;
			EmitMouseScroll(scroll);
			return 0;
		}
		else if (msg == WM_MOUSEHWHEEL)
		{
			int   delta = GET_WHEEL_DELTA_WPARAM(wParam);
			float scroll = (float)delta / (float)WHEEL_DELTA;
			EmitMouseHorizontalScroll(scroll);
			return 0;
		}
		else if (msg == WM_CAPTURECHANGED)
		{
			if (reinterpret_cast<HWND>(lParam) != _hWnd)
			{
				_mouseButtonsDown = 0;
			}
			return 0;
		}
		else if (msg == WM_SETFOCUS)
		{
			SetFocusedInternal(true);
			return 0;
		}
		else if (msg == WM_KILLFOCUS)
		{
			// The release of the keys held meanwhile goes to the window getting the focus (e.g. Alt of Alt+Tab):
			// the FocusLost event lets them be released here too
			SetFocusedInternal(false);
			return 0;
		}
		else if (msg == WM_ERASEBKGND)
		{
			return 1;
		}
		else if (msg == WM_NCCALCSIZE && _customTitleBar && wParam == TRUE)
		{
			// Whole window is client area, a maximized window overflows the monitor by the frame thickness so pull it back
			if (::IsZoomed(_hWnd))
			{
				NCCALCSIZE_PARAMS* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
				int                frame = GetResizeFrameThickness(_hWnd);
				params->rgrc[0].left += frame;
				params->rgrc[0].top += frame;
				params->rgrc[0].right -= frame;
				params->rgrc[0].bottom -= frame;
			}
			return 0;
		}
		else if (msg == WM_NCHITTEST && _customTitleBar)
		{
			POINT point = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};

			if (::IsZoomed(_hWnd) == FALSE)
			{
				RECT windowRect;
				::GetWindowRect(_hWnd, &windowRect);
				int frame = GetResizeFrameThickness(_hWnd);

				bool left = point.x < windowRect.left + frame;
				bool right = point.x >= windowRect.right - frame;
				bool top = point.y < windowRect.top + frame;
				bool bottom = point.y >= windowRect.bottom - frame;

				if (top && left)
					return HTTOPLEFT;
				if (top && right)
					return HTTOPRIGHT;
				if (bottom && left)
					return HTBOTTOMLEFT;
				if (bottom && right)
					return HTBOTTOMRIGHT;
				if (left)
					return HTLEFT;
				if (right)
					return HTRIGHT;
				if (top)
					return HTTOP;
				if (bottom)
					return HTBOTTOM;
			}

			::ScreenToClient(_hWnd, &point);
			if (IsInTitleBarDragArea(Vector2(static_cast<float>(point.x), static_cast<float>(point.y))))
			{
				return HTCAPTION;
			}
			return HTCLIENT;
		}
		else if (msg == WM_NCMOUSEMOVE && _customTitleBar)
		{
			// Keep the app informed while hovering the drag area, otherwise the last hovered title bar item stays highlighted
			POINT point = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
			::ScreenToClient(_hWnd, &point);
			SetMousePosition(Vector2(point.x, point.y));
			EmitMouseMoved(point.x, point.y);
			return ::DefWindowProcW(_hWnd, msg, wParam, lParam);
		}
		else if (msg == WM_MOVE)
		{
			_position.SetX(GET_X_LPARAM(lParam));
			_position.SetY(GET_Y_LPARAM(lParam));
			return 0;
		}
		else if (msg == WM_SIZE)
		{
			_sizeLock.lock();
			UINT width = LOWORD(lParam);
			UINT height = HIWORD(lParam);

			ResizeInternal(width, height);
			_sizeLock.unlock();
			return 0;
		}
		else if (msg == WM_SIZING)
		{
			_sizeLock.lock();

			_sizeLock.unlock();
			return 0;
		}
		else if (msg == WM_CLOSE)
		{
			_close = true;
			::DestroyWindow(_hWnd);
			return 0;
		}
		else if (msg == WM_DESTROY)
		{
			HWND hwnd = _hWnd;
			_hWnd = nullptr;
			SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0); // Its last messages (WM_NCDESTROY) to DefWindowProcW, with its handle (see WindowProc)
			if (DisplayManager::GetInstance()->GetMainWindow() == this)
			{
				PostQuitMessage(0);
			}
			return ::DefWindowProcW(hwnd, msg, wParam, lParam); // todo ?
		}
		else if (msg == WM_USER + 3)
		{
			_runOnWin32ThreadMutex.lock();
			for (const std::function<void()>& function : _runOnWin32Thread)
			{
				function();
			}
			_runOnWin32Thread.Clear();
			_runOnWin32ThreadMutex.unlock();
			return 0;
		}

		return ::DefWindowProcW(_hWnd, msg, wParam, lParam);
	}

	/// @brief
	Win32Window::Win32Window(bool hidden)
	: DesktopWindow()
	, _hidden(hidden)
	{
		_hWndThreadId = Thread::GetCurrentThreadId();

		_hInstance = ::GetModuleHandleW(NULL);
	}

	/// @brief
	Win32Window::~Win32Window()
	{
		if (_hWnd != NULL)
		{
			::DestroyWindow(_hWnd);
		}
	}

	/// @brief
	void Win32Window::Update()
	{
		DesktopWindow::Update();

		/*
		if (_hWndThreadId != Thread::GetCurrentThreadId())
		{
		    return;
		}

		for (const std::function<void()>& function : _runOnWin32Thread)
		{
		    function();
		}
		_runOnWin32Thread.Clear();
		*/
		/*
		::MSG msg;
		::ZeroMemory(&msg, sizeof(msg));

		while (::PeekMessage(&msg, _hWnd, 0, 0, PM_REMOVE) != 0)
		{
		    ::TranslateMessage(&msg);
		    ::DispatchMessage(&msg);
		}
		*/
	}

	bool Win32Window::CreateHWND()
	{
		Assert(_hWnd == nullptr);
		// Titled with the application's name (see DisplayManager::SetApplicationIdentity), its UTF-8 made UTF-16
		const char*     title = DisplayManager::GetInstance()->GetApplicationName();
		const size_t    titleSize = StringConversion::StringToWStringSize(title);
		Vector<wchar_t> titleUtf16(static_cast<uint32_t>(titleSize + 1));
		StringConversion::StringToWString(title, titleUtf16.Data(), titleSize);
		titleUtf16[static_cast<uint32_t>(titleSize)] = L'\0';
		_hWnd = CreateWindowExW(0, Win32DisplayManager::_className, titleUtf16.Data(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, _width, _height, nullptr, nullptr,
		                        _hInstance, nullptr);

		if (_hWnd == nullptr)
		{
			OUTPUT_ERROR("DesktopWindow: Unable to CreateWindow -> {}", OS::GetLastWin32ErrorMessage());
			return false;
		}
		SetWindowLongPtrW(_hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
		// The WM_SIZE sent by CreateWindowExW came before GWLP_USERDATA, lost: _width/_height kept the size asked for the whole window,
		// not its client area (what the swap chain is created at), and the next SetSize to that same size changes nothing
		SyncClientSize();
		if (_hidden == false)
		{
			ShowWindow(_hWnd, SW_NORMAL);
		}

		return true;
	}

	/// @brief
	/// @return
	HWND Win32Window::GetWindowHandle() const
	{
		return _hWnd;
	}

	/// @brief
	/// @return
	HINSTANCE Win32Window::GetInstanceHandle() const
	{
		return _hInstance;
	}

	void Win32Window::SetDecoration(bool decoration)
	{
		RunOnWin32Thread([this, decoration]() {
			if (decoration == false)
			{
				LONG_PTR style = GetWindowLongPtrW(_hWnd, GWL_STYLE);
				style &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
				style |= WS_POPUP;
				SetWindowLongPtrW(_hWnd, GWL_STYLE, style);
				SetWindowPos(_hWnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
				SyncClientSize();
			}
		});
	}

	/// @brief After a frame change (SWP_FRAMECHANGED with SWP_NOSIZE): the client area changed without the window, and no WM_SIZE says it
	/// (seen on the hidden main window going to the custom title bar: the size kept the old frame's client, the swap chain too, black bands)
	void Win32Window::SyncClientSize()
	{
		RECT clientRect;
		if (::GetClientRect(_hWnd, &clientRect))
		{
			_sizeLock.lock();
			ResizeInternal(static_cast<uint16_t>(clientRect.right - clientRect.left), static_cast<uint16_t>(clientRect.bottom - clientRect.top));
			_sizeLock.unlock();
		}
	}

	void Win32Window::SetCustomTitleBar(bool customTitleBar)
	{
		RunOnWin32Thread(
			[this, customTitleBar]()
			{
				_customTitleBar = customTitleBar;

				// Keep a 1px DWM frame so the window keeps its shadow and Win11 rounded corners
				MARGINS margins = {0, 0, customTitleBar ? 1 : 0, 0};
				::DwmExtendFrameIntoClientArea(_hWnd, &margins);
				::SetWindowPos(_hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
				SyncClientSize();
			});
	}

	void Win32Window::SetSize(uint16_t width, uint16_t height)
	{
		// _width/_height are updated by WM_SIZE (ResizeInternal), setting them here would swallow the Resized event and the swap chain would keep its old size
		RunOnWin32Thread([this, width, height]() {
			RECT rect = { 0, 0, static_cast<LONG>(width), static_cast<LONG>(height) };
			if (_customTitleBar == false) // With a custom title bar the whole window is client area
			{
				DWORD style = GetWindowLong(_hWnd, GWL_STYLE);
				DWORD exStyle = GetWindowLong(_hWnd, GWL_EXSTYLE);
				BOOL hasMenu = (GetMenu(_hWnd) != nullptr);
				AdjustWindowRectEx(&rect, style, hasMenu, exStyle);
			}

			int totalWidth  = rect.right - rect.left;
			int totalHeight = rect.bottom - rect.top;

			SetWindowPos(_hWnd, nullptr, 0, 0, totalWidth, totalHeight, SWP_NOMOVE | SWP_NOZORDER);
		});
	}

	void Win32Window::CenterToScreen()
	{
		RunOnWin32Thread(
			[this]()
			{
				RECT windowRect;
				GetWindowRect(_hWnd, &windowRect);
				int x = static_cast<int>(GetSystemMetrics(SM_CXSCREEN) * 0.5f - (windowRect.right - windowRect.left) * 0.5f);
				int y = static_cast<int>(GetSystemMetrics(SM_CYSCREEN) * 0.5f - (windowRect.bottom - windowRect.top) * 0.5f);
				SetWindowPos(_hWnd, nullptr, x, y, 0, 0, SWP_NOSIZE);
			});
	}

	void Win32Window::Maximize()
	{
		RunOnWin32Thread([this]() { ShowWindow(_hWnd, SW_MAXIMIZE); });
	}

	void Win32Window::Minimize()
	{
		RunOnWin32Thread([this]() { ShowWindow(_hWnd, SW_MINIMIZE); });
	}

	void Win32Window::Restore()
	{
		RunOnWin32Thread([this]() { ShowWindow(_hWnd, SW_RESTORE); });
	}

	bool Win32Window::IsWindowMaximized() const
	{
		return ::IsZoomed(_hWnd) == TRUE;
	}

	void Win32Window::SetVisible(bool visible)
	{
		RunOnWin32Thread(
			[this, visible]()
			{
				if (visible)
				{
					// SW_SHOW and not SW_NORMAL: it keeps the window maximized (or minimized). The main window, created hidden, is shown on the
					// first frame (GraphicApplication), after the editor may have maximized it (a project opened from the command line)
					ShowWindow(_hWnd, SW_SHOW);
				}
				else
				{
					ShowWindow(_hWnd, SW_HIDE);
				}
			});
	}

	void Win32Window::ShowWithoutActivation()
	{
		RunOnWin32Thread([this]() { ShowWindow(_hWnd, SW_SHOWNA); });
	}

	/// @brief Captures the mouse on the first button down, released with the last button up
	/// @param button
	void Win32Window::OnMouseButtonDown(MouseButton button)
	{
		if (_mouseButtonsDown == 0 && ::GetCapture() == nullptr)
		{
			::SetCapture(_hWnd);
		}
		_mouseButtonsDown |= 1u << static_cast<uint32_t>(button);
		EmitMouseButtonPressed(button);
	}

	/// @brief
	/// @param button
	void Win32Window::OnMouseButtonUp(MouseButton button)
	{
		_mouseButtonsDown &= ~(1u << static_cast<uint32_t>(button));
		if (_mouseButtonsDown == 0 && ::GetCapture() == _hWnd)
		{
			::ReleaseCapture();
		}
		EmitMouseButtonReleased(button);
	}

	void Win32Window::SetTitle(const char* title)
	{
		size_t size = StringConversion::StringToWStringSize(title);
		wchar_t* titleUtf16 = DefaultAllocator::GetInstance().Allocate<wchar_t>(sizeof(wchar_t) * (size + 1));
		StringConversion::StringToWString(title, titleUtf16, size);
		titleUtf16[size] = L'\0';

		RunOnWin32Thread(
			[this, titleUtf16]()
			{
				SetWindowTextW(_hWnd, titleUtf16);
				DefaultAllocator::GetInstance().Free(titleUtf16);
			});
	}

	void Win32Window::SetPosition(const Vector2& position)
	{
		Vector2 pos = position;
		_position = pos;
		RunOnWin32Thread(
			[this, pos]()
			{
				SetWindowPos(_hWnd, NULL, pos.GetX(), pos.GetY(), 0, 0, SWP_NOSIZE | SWP_NOZORDER);
				POINT point = { 0, 0 };
    			::ClientToScreen(_hWnd, &point);
				_position.SetX(point.x);
				_position.SetY(point.y);
			});
	}

	void Win32Window::RunOnWin32Thread(std::function<void()> codeToRun)
	{
		if (_hWndThreadId == Thread::GetCurrentThreadId())
		{
			codeToRun();
		}
		else
		{
			_runOnWin32ThreadMutex.lock();
			if (_runOnWin32Thread.Empty())
			{
				if (PostMessageW(_hWnd, WM_USER + 3, 0, 0) == FALSE)
				{
					OUTPUT_ERROR("RunOnWin32Thread PostMessageW: {}", OS::GetLastWin32ErrorMessage());
				}
			}
			_runOnWin32Thread.push_back(codeToRun);
			_runOnWin32ThreadMutex.unlock();
		}
	}

	/// @brief
	/// @return
	Thread::Id Win32Window::GetMessageLoopThreadId() const
	{
		return _hWndThreadId;
	}

	void Win32Window::LockSize()
	{
		_sizeLock.lock();
	}

	void Win32Window::UnlockSize()
	{
		_sizeLock.unlock();
	}
}
