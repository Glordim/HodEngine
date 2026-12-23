#pragma once
#include "HodEngine/ImGui/Export.hpp"

#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>

#include <HodEngine/ImGui/DearImGui/imgui.h>

#include "HodEngine/Core/TypeTrait.hpp"

#include "HodEngine/Core/String.hpp"
#include <cstring>
#include <functional>

namespace hod::inline imgui
{
	/// @brief
	class HOD_IMGUI_API Window
	{
		REFLECTED_CLASS_NO_PARENT(Window)

	public:
		Window();
		virtual ~Window() = default;

	public:
		virtual bool Draw();

		virtual void DrawContent() = 0;

		bool IsClosed() const;
		void Close();

		/// @brief The mouse was over it, it had the focus, at its last Draw: its child windows, the windows docked into it and the popups it
		/// opened included (a window that closes when clicked elsewhere, as a popup)
		bool IsHovered() const;
		bool IsFocused() const;

		const char* GetIdentifier();

		void     SetId(uint64_t id);
		uint64_t GetId() const;

		void             SetFlags(ImGuiWindowFlags flags);
		ImGuiWindowFlags GetFlags() const;

		void SetTitle(std::string_view title);

		/// @brief On its next draw, centered on the window drawing now: the one opening it (from its menus, its buttons), the OS window
		/// for the main menu bar. Call it right after opening it (see ImGuiManager::OpenWindow)
		void CenterOnCurrentWindow();

		/// @brief On its next draw, next to the last item (the button opening it): above it when the item is in the lower half of its OS
		/// window, below otherwise, aligned on its right edge when in the right half, on its left edge otherwise
		void AnchorOnLastItem();
		/// @brief As AnchorOnLastItem, on an item drawn before (its rect, as ImGui::GetItemRectMin/Max, and the OS window it's in): from a
		/// menu of a button, the button rather than the menu item
		void AnchorOnItem(const ImVec2& itemMin, const ImVec2& itemMax, ImGuiViewport* viewport);

		/// @brief For a popup or a modal: ImGui::SetNextWindowPos centered on the window drawing now (see CenterOnCurrentWindow), when it
		/// appears. Call it right before ImGui::BeginPopup / BeginPopupModal
		static void CenterNextWindowOnCurrentWindow();

		/// @brief Its size the first time it is ever shown (no size saved from a previous session)
		void SetInitialSize(const ImVec2& size);

	public:
		// ImGui has no dedicated tab padding: dock tab bars and docked window title bars use style.FramePadding.
		// Push it around ImGui::Begin() of dockable windows, ImGui::DockSpace() and ImGui::NewFrame() (floating dock nodes).
		static constexpr ImVec2 DockTabFramePadding = ImVec2(10.0f, 6.0f);

		static void PushDockTabStyle();
		static void PopDockTabStyle();

	protected:
		/// @brief Its initial size and its pending placement (CenterOnCurrentWindow, AnchorOnLastItem): call it right before ImGui::Begin
		/// in a Draw override
		void SetNextWindowPlacement();

		void DrawDockTabContextMenu();

		/// @brief In a Draw override: ResetHoverAndFocus first, then TrackHoverAndFocus right after each ImGui::Begin, its own and the ones of
		/// the windows of its own drawn after (AssetBrowserWindow's panels)
		void ResetHoverAndFocus();
		void TrackHoverAndFocus();

		static void ExtendClipRectToWindowLeftEdge();

	private:
		bool _closed = false;
		bool _hovered = false; // See IsHovered
		bool _focused = false;

		String   _title;
		String   _identifier;
		uint64_t _id = 0;

		ImGuiWindowFlags _flags = 0;

		ImVec2 _initialSize = ImVec2(0.0f, 0.0f);
		bool   _placeOnNextDraw = false;
		ImVec2 _placePosition;
		ImVec2 _placePivot;
	};
}
