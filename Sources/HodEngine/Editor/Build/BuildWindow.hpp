#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Core/FileSystem/Path.hpp>

#include <string_view>

namespace hod::inline editor
{
	class BuildJob;

	/// @brief The window following a BuildJob, not modal, closed without stopping it: where it is in a line (the owner's words for building,
	/// failed, succeeded), Retry once it failed, Open folder once it succeeded (what it made), its steps, then its output. Hot Reload's, the
	/// application's (see Editor)
	class HOD_EDITOR_API BuildWindow
	{
	public:
		/// @param title Its ImGui name, its id after "###" (kept while its title changes): a static string
		explicit BuildWindow(const char* title);

	public:
		/// @brief Shown, brought to the front
		void Open();
		void Close();
		bool IsOpen() const;

		/// @brief Each frame, nothing while it is closed
		/// @param retryDisabledReason Not null: Retry disabled, why in its tooltip
		/// @param outputFolder Not empty: once it succeeded, Open folder opens it in the platform's file explorer
		/// @return Retry was pressed: the owner starts it again
		bool Draw(const BuildJob& build, std::string_view building, std::string_view failed, std::string_view succeeded, const char* retryDisabledReason = nullptr,
		          const Path& outputFolder = Path());

	private:
		const char* _title = nullptr;
		bool        _open = false;
		bool        _focus = false; // Brought to the front once drawn (see Open)
	};
}
