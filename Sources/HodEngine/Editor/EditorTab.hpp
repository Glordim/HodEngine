#pragma once
#include "HodEngine/Editor/Export.hpp"

#include "HodEngine/Core/String.hpp"
#include "HodEngine/Core/Vector.hpp"
#include <memory>
#include <string_view>

#include <HodEngine/ImGui/DearImGui/imgui.h>

#include <HodEngine/Editor/AssetContainer.hpp>
#include <HodEngine/Editor/UndoHistory.hpp>

namespace hod::inline core
{
	class Document;
}

namespace hod::inline editor
{
	class Asset;
	class EditorTabWindow;

	class HOD_EDITOR_API EditorTab
	{
	public:
		EditorTab(std::shared_ptr<Asset> asset, const char* icon = nullptr);
		virtual ~EditorTab();

		bool                   Draw();
		std::shared_ptr<Asset> GetAsset() const;

		bool IsDirty() const;
		// An edit was made. With undo (see CaptureUndoState), it becomes an undo step once over: at the end of the frame no widget
		// is active nor the mouse's left button down, so a whole drag or text input makes one step. undoLabel names it (e.g.
		// "Rename", shown as "Undo Rename"), the last one given before the step is made wins.
		void MarkAsDirty(std::string_view undoLabel = {});
		bool Save();

		// Save As: the tab's content written as a new asset (new UID, the asset it was opened from left as last saved), which the
		// tab then edits. RequestSaveAs asks where (a modal, see DrawSaveAs), SaveAs writes it.
		bool CanSaveAs() const;
		void RequestSaveAs();
		bool SaveAs(const Path& path);

		// Undo/redo, for the tabs implementing CaptureUndoState: each tab has its own history (see UndoHistory)
		bool          CanUndo() const;
		bool          CanRedo() const;
		const String& GetUndoLabel() const;
		const String& GetRedoLabel() const;
		bool          Undo();
		bool          Redo();

		/// @brief A reload of the modules (see Editor::ReloadModules): a tab that may hold their code (its types: components, data
		/// structs, UI nodes...) is deleted before they go, and a new one of its asset opened once they are back, given what it had
		struct ReopenState
		{
			/// @brief A window of the tab
			struct KeptWindow
			{
				String _typeName;   // The new tab's window of this type is put where it was
				String _identifier; // As ImGui knows it (see imgui::Window::GetIdentifier)
			};

			std::shared_ptr<Asset> _asset;
			bool                   _dirty = false;
			String                 _undoState;            // Its edited state when it is dirty (see CaptureUndoState), as an undo step keeps it
			bool                   _editPrepared = false; // Its checkout (see MarkAsDirty), the new tab's: neither released nor made again
			bool                   _selected = false;
			uint64_t               _id = 0;               // Its identity in the tab bar (see GetId), the new tab's
			ImGuiID                _dockSpaceId = 0;      // Its dock nodes, copied into the new tab's dockspace (see CreateLayout)
			Vector<KeptWindow>     _windows;
			String                 _viewState;            // What the user looked at in it (see CaptureViewState)
		};

		/// @brief CaptureUndoState is implemented: its edited state can be kept (undo, a reload of the modules). Found on its first frame
		/// drawn, or now if it wasn't drawn yet
		bool HasUndo();
		/// @brief Before it is deleted for a reload of the modules: what opens it again as it is (see Reopen), its changes and its
		/// checkout (not released when it is deleted)
		/// @return false if its changes couldn't be kept (no undo, not captured): reopenState opens it as saved
		bool PrepareReopen(ReopenState& reopenState);
		/// @brief A new tab of the asset, not drawn yet, given what the deleted one had (see PrepareReopen): its identity (its place in the
		/// tab bar, its windows' docking), its changes, its undo history starting from them (not as saved), its checkout, what the user
		/// looked at in it (see RestoreViewState)
		/// @return false if its changes couldn't be restored: what it holds may be part of them
		bool Reopen(const ReopenState& reopenState);

		/// @brief Its identity in the tab bar, unique in the session (its tab item's ImGui id): kept by the tab opened again for a reload of
		/// the modules (see Reopen), ImGui finds back its place and whether it is selected
		uint64_t GetId() const;
		/// @brief Its dockspace's and its windows' (see EditorTabWindow), its own, unique in the session: a tab opened again gets new ones,
		/// the previous tab's layout copied into them (see CreateLayout)
		uint64_t GetLayoutId() const;

		// Whether the tab is the one shown in the tab bar (the last frame it was drawn)
		bool IsSelected() const;

		template<typename _EditorTabWindow_>
		_EditorTabWindow_* OpenWindow();

		void Focus();

	protected:
		virtual void CreateDefaultLayout() = 0;
		virtual void DrawMenuBar() = 0;
		// The popups opened from the menu bar, drawn right after it but with the default style (the menu bar compacts its widgets)
		virtual void DrawMenuBarPopups() {}
		virtual bool DrawContent() = 0;

		/// @brief Serializes this tab's edited data to its Asset. Overridden by tabs that hold savable data.
		virtual bool OnSave(); // TODO make it pure

		/// @brief Undo: writes the whole edited state (what an undo step gives back) to document. Not overridden (returns false), the
		/// tab has no undo. Must give the same document for the same state, the steps being compared to tell an edit from nothing.
		/// Also what keeps its changes through a reload of the modules (see PrepareReopen): a tab holding types of the game (the
		/// project's code may give them) implements it, otherwise it isn't closed before they go.
		virtual bool CaptureUndoState(Document& document);
		/// @brief Gives the tab back the state document holds (see CaptureUndoState).
		virtual bool RestoreUndoState(const Document& document);
		/// @brief Whether undo and redo can be used now (e.g. not in a play mode where editing is suspended)
		virtual bool IsUndoAvailable() const;

		/// @brief What the user looks at in it, not an edit (its selection...), written to document: kept through a reload of the modules
		/// (see PrepareReopen). Not overridden (returns false): nothing kept
		virtual bool CaptureViewState(Document& document);
		/// @brief Given back once its content is there (see Reopen). What document names may be gone (an entity removed meanwhile)
		virtual void RestoreViewState(const Document& document);

	protected:
		String  _title;
		ImGuiID _dockSpaceId;

		AssetContainer _assetContainer;

	private:
		// Undo (see MarkAsDirty)
		void InitUndoHistory();
		void CommitUndoStep();
		bool RestoreUndoStep(const String* state);
		void HandleUndoShortcuts();
		void HandleSaveShortcut();
		bool DrawCloseConfirmation();
		void DrawSaveAs();
		/// @brief Its windows and their docking (on its first frame drawn): the default ones, or where the previous tab had them (see Reopen)
		void CreateLayout();

	private:
		uint64_t                         _id = 0;              // See GetId
		uint64_t                         _layoutId = 0;        // See GetLayoutId
		ImGuiID                          _keptDockSpaceId = 0; // Opened again, not drawn yet: the previous tab's layout (see CreateLayout)
		Vector<ReopenState::KeptWindow> _keptWindows;
		bool                             _layoutHandedOver = false; // To the tab opened again (see PrepareReopen): its dock nodes not removed
		bool _initialLayoutCreated = false;
		bool _dirty = false;
		bool _editPrepared = false; // VersionControl::PrepareEdit called, ReleaseEdit when closed
		bool _selected = false;
		bool _closeRequested = false; // Closed with unsaved changes: Save / Don't Save / Cancel asked first
		bool _closeConfirmed = false; // Saved or discarded in the modal: closes at the start of the next Draw

		// Save As (see RequestSaveAs)
		bool _saveAsRequested = false;
		bool _closeAfterSaveAs = false; // Save asked by the close confirmation of an untitled tab
		Path _saveAsFolder;
		char _saveAsName[256] = {};

		String _icon; // Of the title, rebuilt when the asset changes (see SaveAs)

		UndoHistory _undoHistory;
		bool        _undoInitialized = false;
		bool        _undoEnabled = false; // CaptureUndoState is implemented
		bool        _undoCommitPending = false;
		String      _pendingUndoLabel;

		std::shared_ptr<Asset> _asset;

		Vector<EditorTabWindow*> _windows;

		bool _focus = false;
	};

	template<typename _EditorTabWindow_>
	_EditorTabWindow_* EditorTab::OpenWindow()
	{
		_EditorTabWindow_* window = DefaultAllocator::GetInstance().New<_EditorTabWindow_>(this);
		_windows.push_back(window);
		return window;
	}
}
