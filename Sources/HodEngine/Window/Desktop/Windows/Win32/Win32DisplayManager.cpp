#include "HodEngine/Window/Pch.hpp"
#include "HodEngine/Window/Desktop/Windows/Win32/Win32Cursor.hpp"
#include "HodEngine/Window/Desktop/Windows/Win32/Win32DisplayManager.hpp"
#include "HodEngine/Window/Desktop/Windows/Win32/Win32Window.hpp"

#include <HodEngine/Core/OS.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>

#include <ole2.h>
#include <winuser.h>

#undef CreateWindow

namespace hod::inline window
{
	constexpr UINT WM_CREATE_WINDOW = WM_USER + 1;
	constexpr UINT WM_DESTROY_WINDOW = WM_USER + 2;

	_SingletonOverrideConstructor(Win32DisplayManager)
	: DesktopDisplayManager()
	{
	}

	/// @brief
	/// @return
	bool Win32DisplayManager::Initialize()
	{
		SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

		HRESULT oleResult = OleInitialize(nullptr);
		if (FAILED(oleResult))
		{
			// Typically RPC_E_CHANGED_MODE: COM already initialized as MTA on this thread, shell dialogs and drag & drop will misbehave
			OUTPUT_ERROR("Win32DisplayManager: OleInitialize failed (0x{:08X}), the UI thread must be a single-threaded apartment", static_cast<uint32_t>(oleResult));
		}

		_hInstance = ::GetModuleHandleW(NULL);

		WNDCLASSEXW windowClass;
		ZeroMemory(&windowClass, sizeof(WNDCLASSEXW));
		windowClass.cbSize = sizeof(WNDCLASSEXW);
		windowClass.style = CS_HREDRAW | CS_VREDRAW;
		windowClass.lpfnWndProc = &Win32Window::WindowProc;
		windowClass.cbClsExtra = 0;
		windowClass.cbWndExtra = 0;
		windowClass.hInstance = _hInstance;
		windowClass.hCursor = ::LoadCursorW(_hInstance, MAKEINTRESOURCEW(32512)); // IDC_ARROW
		windowClass.hbrBackground = ::CreateSolidBrush(RGB(0, 0, 0));
		windowClass.lpszMenuName = NULL;
		windowClass.lpszClassName = _className;
		windowClass.hIcon = LoadIconW(_hInstance, MAKEINTRESOURCEW(101));
		windowClass.hIconSm = LoadIconW(_hInstance, MAKEINTRESOURCEW(101));
		windowClass.hbrBackground = NULL;

		_class = ::RegisterClassExW(&windowClass);
		if (_class == INVALID_ATOM)
		{
			OUTPUT_ERROR("Win32DisplayManager: Unable to RegisterClass -> {}", OS::GetLastWin32ErrorMessage());
			return false;
		}

		MSG msg = {};
		// Use PeekMessage with PM_NOREMOVE to ensure WindowMessageQueue creation
		PeekMessageW(&msg, NULL, 0, 0, PM_NOREMOVE);

		_mainThreadId = Thread::GetCurrentThreadId();
		// Hidden until the app has sized/placed it and rendered a first frame (no blank window during renderer init)
		_mainWindow = CreateWindow(true);
		return true;
	}

	void Win32DisplayManager::Update()
	{
		MSG msg = {};
		while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE) == TRUE) // W: a Unicode window's characters stay UTF-16
		{
			if (msg.hwnd == nullptr)
			{
				if (msg.message == WM_CREATE_WINDOW)
				{
					Win32Window* window = reinterpret_cast<Win32Window*>(msg.wParam);
					window->CreateHWND();
				}
				else if (msg.message == WM_DESTROY_WINDOW)
				{
					Win32Window* window = reinterpret_cast<Win32Window*>(msg.wParam);
					DefaultAllocator::GetInstance().Delete(window);
				}
			}
			else
			{
				TranslateMessage(&msg);
				DispatchMessageW(&msg);
			}
		}

		for (Window* window : _windows)
		{
			window->Update();
		}
	}

	/// @brief
	void Win32DisplayManager::Terminate()
	{
		if (_class != INVALID_ATOM)
		{
			::UnregisterClassW(_className, _hInstance);
			_class = INVALID_ATOM;
		}

		_hInstance = NULL;

		OleUninitialize();
	}

	/// @brief
	/// @return
	Window* Win32DisplayManager::CreateWindow(bool hidden)
	{
		Win32Window* window = DefaultAllocator::GetInstance().New<Win32Window>(hidden);
		if (_mainThreadId == Thread::GetCurrentThreadId())
		{
			window->CreateHWND();
		}
		else
		{
			if (PostThreadMessageW(_mainThreadId, WM_CREATE_WINDOW, reinterpret_cast<WPARAM>(window), 0) == FALSE)
			{
				OUTPUT_ERROR("CreateWindow PostThreadMessageA: {}", OS::GetLastWin32ErrorMessage());
				DefaultAllocator::GetInstance().Delete(window);
				return nullptr;
			}
		}
		_windows.push_back(window);
		return window;
	}

	/// @brief
	/// @param window
	void Win32DisplayManager::DestroyWindow(Window* window)
	{
		auto it = std::find(_windows.Begin(), _windows.End(), window);
		if (it != _windows.End())
		{
			_windows.Erase(it);
		}
		if (_mainThreadId == Thread::GetCurrentThreadId())
		{
			DefaultAllocator::GetInstance().Delete(window);
		}
		else
		{
			if (PostThreadMessageW(_mainThreadId, WM_DESTROY_WINDOW, reinterpret_cast<WPARAM>(window), 0) == FALSE)
			{
				OUTPUT_ERROR("DestroyWindow PostThreadMessageA: {}", OS::GetLastWin32ErrorMessage());
			}
		}
	}

	Cursor* Win32DisplayManager::CreateBuiltinCursor(BuiltinCursor builtinCursor)
	{
		// A resource's number (MAKEINTRESOURCE), not a text: the same for the W function
		static const LPCWSTR builtinWin32CursorNames[static_cast<uint32_t>(BuiltinCursor::Count)] = {
			reinterpret_cast<LPCWSTR>(IDC_ARROW),    reinterpret_cast<LPCWSTR>(IDC_IBEAM),    reinterpret_cast<LPCWSTR>(IDC_WAIT),   reinterpret_cast<LPCWSTR>(IDC_CROSS),
			reinterpret_cast<LPCWSTR>(IDC_NO),       reinterpret_cast<LPCWSTR>(IDC_HAND),     reinterpret_cast<LPCWSTR>(IDC_SIZEWE), reinterpret_cast<LPCWSTR>(IDC_SIZENS),
			reinterpret_cast<LPCWSTR>(IDC_SIZENESW), reinterpret_cast<LPCWSTR>(IDC_SIZENWSE),
		};

		HCURSOR cursorHandle = LoadCursorW(nullptr, builtinWin32CursorNames[static_cast<uint32_t>(builtinCursor)]);
		return DefaultAllocator::GetInstance().New<Win32Cursor>(cursorHandle);
	}

	/// @brief
	/// @return
	Vector<DesktopDisplayManager::Monitor> Win32DisplayManager::GetMonitors() const
	{
		Vector<Monitor> monitors;
		EnumDisplayMonitors(
			nullptr, nullptr,
			[](HMONITOR monitorHandle, HDC, LPRECT, LPARAM userData) -> BOOL
			{
				MONITORINFO info = {};
				info.cbSize = sizeof(MONITORINFO);
				if (GetMonitorInfoW(monitorHandle, &info) == FALSE)
				{
					return TRUE;
				}

				Monitor monitor;
				monitor._position = Vector2((float)info.rcMonitor.left, (float)info.rcMonitor.top);
				monitor._size = Vector2((float)(info.rcMonitor.right - info.rcMonitor.left), (float)(info.rcMonitor.bottom - info.rcMonitor.top));
				monitor._workPosition = Vector2((float)info.rcWork.left, (float)info.rcWork.top);
				monitor._workSize = Vector2((float)(info.rcWork.right - info.rcWork.left), (float)(info.rcWork.bottom - info.rcWork.top));
				monitor._primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;

				Vector<Monitor>& monitorList = *reinterpret_cast<Vector<Monitor>*>(userData);
				if (monitor._primary)
				{
					monitorList.Insert(monitorList.Begin(), monitor);
				}
				else
				{
					monitorList.PushBack(monitor);
				}
				return TRUE;
			},
			reinterpret_cast<LPARAM>(&monitors));
		return monitors;
	}
}
