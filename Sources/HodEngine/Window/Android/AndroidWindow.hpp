#pragma once
#include "HodEngine/Window/Export.hpp"
#include "HodEngine/Window/Window.hpp"

struct ANativeWindow;

namespace hod::inline window
{
	/// @brief 
	class HOD_WINDOW_API AndroidWindow : public Window
	{
	public:
								AndroidWindow(ANativeWindow* nativeWindow);

		ANativeWindow*			GetNativeWindow() const;

		/// @brief Its activity is destroyed: the application stops
		void					Close();

	private:

		ANativeWindow*			_nativeWindow = nullptr;
	};
}
