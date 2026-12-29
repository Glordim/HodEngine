#pragma once
#include "HodEngine/Window/Export.hpp"

#include "HodEngine/Window/Desktop/DesktopWindow.hpp"

#include <HodEngine/Core/StringConversion.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>

#include <mutex>

struct HWND__;
using HWND = HWND__*;
struct HINSTANCE__;
using HINSTANCE = HINSTANCE__*;
using UINT = unsigned int;
using WPARAM = uint64_t;
using LPARAM = int64_t;
using LRESULT = int64_t;

namespace hod::inline window
{
	/// @brief
	class HOD_WINDOW_API Win32Window : public DesktopWindow
	{
	public:
		static LRESULT WindowProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

	public:
		Win32Window(bool hidden = false);
		~Win32Window() override;

		void Update() override;

		HWND      GetWindowHandle() const;
		HINSTANCE GetInstanceHandle() const;

		void SetSize(uint16_t width, uint16_t height) override;
		void CenterToScreen() override;
		void Maximize() override;
		void Minimize() override;
		void Restore() override;
		bool IsWindowMaximized() const override;

		void LockSize();
		void UnlockSize();

		void SetVisible(bool visible) override;
		void ShowWithoutActivation() override;

		void SetTitle(const char* title) override;
		void SetDecoration(bool decoration) override;
		void SetCustomTitleBar(bool customTitleBar) override;

		void SetPosition(const Vector2& position) override;

		void       RunOnWin32Thread(std::function<void()> codeToRun);
		Thread::Id GetMessageLoopThreadId() const;

		bool CreateHWND();

	private:
		LRESULT InternalWindowProc(UINT msg, WPARAM wParam, LPARAM lParam);

		void OnMouseButtonDown(MouseButton button);
		void OnMouseButtonUp(MouseButton button);

		void SyncClientSize();

	private:
		HINSTANCE _hInstance = nullptr;
		HWND      _hWnd = nullptr;

		StringConversion::Utf16Decoder _charDecoder; // WM_CHAR's code units, a pair of surrogates in two messages

		Thread::Id _hWndThreadId;

		std::mutex                    _runOnWin32ThreadMutex;
		Vector<std::function<void()>> _runOnWin32Thread;

		std::mutex _sizeLock;

		bool _hidden = false;
		bool _customTitleBar = false;

		// Buttons currently held, to capture the mouse while any is down: a drag keeps receiving events outside the window
		uint32_t _mouseButtonsDown = 0;
	};
}
