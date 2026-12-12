#pragma once
#include "HodEngine/GameEditor/Export.hpp"

#include "HodEngine/Editor/EditorTabWindow.hpp"
#include "HodEngine/Editor/Framing.hpp"
#include "HodEngine/Editor/Gizmos/GizmoViewport.hpp"
#include "HodEngine/Editor/ViewportNavigation.hpp"
#include "HodEngine/GameEditor/EntityBasedTabEditor/ViewportDebugView.hpp"

#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/Core/Weakable/WeakPtr.hpp>
#include <HodEngine/Math/Matrix4.hpp>
#include <HodEngine/Math/Vector2.hpp>

#include <HodEngine/ImGui/DearImGui/imgui.h>

namespace hod::inline rhi
{
	class RenderTarget;
}

namespace hod::inline renderer
{
	class ReadbackRenderTarget;
	class RenderView;
}

namespace hod::inline game
{
	class Component;
	class Entity;
}

namespace hod::inline editor
{
	/// @brief
	class HOD_GAME_EDITOR_API ViewportWindow : public EditorTabWindow, public GizmoViewport
	{
		REFLECTED_CLASS(ViewportWindow, EditorTabWindow)

	public:
		ViewportWindow() = default; // todo remove
		ViewportWindow(EditorTab* editorTab);
		~ViewportWindow() override;

	public:
		bool Draw() override;
		void DrawContent() override;

		RenderView*   GetRenderView() override;
		ReadbackRenderTarget* GetPickingRenderTarget() const override;
		const Matrix4&          GetProjectionMatrix() const override;
		const Matrix4&          GetViewMatrix() const override;
		float                   GetCameraSize() const override;

		const Vector2& GetPlayRatio() const override;

		/// @brief true while the mouse is used by the toolbar floating over the viewport, by the camera's navigation or by a drag
		/// while playing (see ViewportPlayDrag), the viewport and its gizmos must then ignore it
		bool IsMouseCaptured() const override;

		/// @brief Playing, not paused, and not switched to the edit view (see _editViewWhilePlaying): the game's camera at the play
		/// resolution, the mouse is the game's (see ViewportGamePointer). Otherwise the edit view: the editor's camera, its navigation,
		/// the selection and the gizmos
		bool IsGameView() const;

	private:
		void DrawToolbar();
		void DrawViewport();

		/// @brief The world's render, or the enabled debug view's (see ViewportDebugView)
		void DrawWorld(RenderView& renderView);

		/// @brief The active entity held by the handles of its node: the other selected entities moved along, and, the world running, what
		/// they and their descendants have told once (ComponentGizmo::OnHeld). After the gizmos, each frame
		/// @param activeMoved By its gizmo, this frame
		void UpdateHeldEntities(Entity* activeEntity, bool activeMoved);
		void HoldEntities(Entity* activeEntity);
		/// @brief None held anymore, their components told (ComponentGizmo::OnReleased): the drag ended, or the edit view isn't drawn
		void ReleaseHeldEntities();
		/// @brief Where the held entities are from the active one's, in the world
		void MoveHeldEntities(const Vector2& activePosition);

		Vector2 ScreenToWorld(const ImVec2& screenPosition, const ImVec2& imagePosition, const ImVec2& imageSize) const;
		ImVec2  WorldToScreen(const Vector2& worldPosition, const ImVec2& imagePosition, const ImVec2& imageSize) const;

		// Rectangle selection: a left press not on a gizmo's handle, dragged past ImGui's drag threshold, selects the entities drawn inside
		// the rectangle instead of the clicked one (Ctrl or Shift held at the press: added to the selection). Escape gives back the selection
		// from before the press.
		enum class MarqueeState : uint8_t
		{
			None,
			Pending,   // pressed, not dragged far enough yet: still a click
			Active,    // dragging, the selection follows the rectangle
			Cancelled, // Escape: nothing more until the button is released
		};

		void            StartMarquee(const Vector2& worldPosition, bool additive);
		void            UpdateMarquee(const ImVec2& imagePosition, const ImVec2& imageSize);
		void            DrawMarquee(const ImVec2& imagePosition, const ImVec2& imageSize);
		Vector<Entity*> CollectEntitiesInRect(const Vector2& min, const Vector2& max) const;

		RenderView*   _renderView = nullptr;
		RenderTarget* _renderTarget = nullptr;
		ReadbackRenderTarget* _pickingRenderTarget = nullptr;

		Matrix4 _projection;
		Matrix4 _view;

		Vector2 _playRatio = Vector2(16.0f, 9.0f);

		// The camera, panned and zoomed as the UI prefab editor's (see ViewportNavigation). At zoom 1 the view shows DefaultCameraSize
		// world units above and below its center (GetCameraSize: at the current zoom)
		static constexpr float DefaultCameraSize = 5.0f;

		FramingCamera      _camera;
		ViewportNavigation _navigation;

		bool _debugPicker = false;

		ViewportDebugViewMode _debugViewMode = ViewportDebugViewMode::Replace; // Kept when switching debug views

		bool  _drawGrid = true;
		float _gridCellSize = 1.0f; // world units, at the default camera size (see ViewportGrid)

		bool _mouseOverToolbar = false;

		// While the handles of the active entity's node are dragged: the other selected entities, each kept at its place from it when pressed
		struct HeldEntity
		{
			WeakPtr<Entity> _entity;
			Vector2         _offset; // From the active entity, in the world
		};

		WeakPtr<Entity>    _heldActiveEntity; // Null: none held
		Vector<HeldEntity> _heldEntities;
		/// @brief Those told (ComponentGizmo::OnHeld), the world running: told when released
		Vector<WeakPtr<Component>> _heldComponents;

		MarqueeState            _marqueeState = MarqueeState::None;
		Vector2                 _marqueeStart = Vector2::Zero; // world space
		bool                    _marqueeAdditive = false;
		Vector<WeakPtr<Entity>> _marqueeSelectionBefore; // at the press: given back by Escape, kept by an additive rectangle
		ImVec4                  _marqueeLastRect;        // in image pixels, the one the selection was last computed for
		// Playing: the edit view instead of the game's (toolbar toggle, Tab). Kept from one play to the next, as the viewport's other
		// settings. Paused, the view is the edit one anyway
		bool _editViewWhilePlaying = false;

		bool    _gamePointerDown = false; // Playing: a press started over the image, the game keeps the mouse until released
		Vector2 _gamePointerPosition = Vector2::Zero;   // The last one dispatched, for the release sent when the game view goes
		Vector2 _gamePointerResolution = Vector2::Zero; // with the button held (paused, switched to the edit view)
	};
}
