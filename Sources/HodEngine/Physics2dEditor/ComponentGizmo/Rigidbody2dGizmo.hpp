#pragma once
#include "HodEngine/Physics2dEditor/Export.hpp"

#include <HodEngine/GameEditor/ComponentGizmo/ComponentGizmo.hpp>
#include <HodEngine/Physics2dComponents/Components/Rigidbody2dComponent.hpp>

namespace hod::inline editor
{
	/// @brief Nothing drawn (its colliders are by theirs, Collider2dGizmo): playing, a dynamic body held by the gizmo of a node is locked,
	/// moved by it only: neither the gravity nor what it touches moves or turns it. Let go, it starts from rest
	class HOD_PHYSICS2D_EDITOR_API Rigidbody2dGizmo : public ComponentGizmo<Rigidbody2dComponent>
	{
	protected:
		bool OnDraw(Rigidbody2dComponent& rigidbody, GizmoViewport& viewport, bool active) override;
		void OnHeld(Rigidbody2dComponent& rigidbody) override;
		void OnReleased(Rigidbody2dComponent& rigidbody) override;
	};
}
