#pragma once
#include "HodEngine/Physics2dEditor/Export.hpp"

#include <HodEngine/GameEditor/ComponentGizmo/ComponentGizmo.hpp>
#include <HodEngine/Physics2dComponents/Components/Collider2dComponent.hpp>

namespace hod::inline editor
{
	/// @brief The outline of a collider's shapes, for the active entity: every collider type, its geometry as its body gets it
	/// (Collider2dComponent::GetGeometry) put in the world
	class HOD_PHYSICS2D_EDITOR_API Collider2dGizmo : public ComponentGizmo<Collider2dComponent>
	{
	protected:
		bool OnDraw(Collider2dComponent& collider2d, GizmoViewport& viewport, bool active) override;
	};
}
