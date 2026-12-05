#include "HodEngine/Physics2dEditor/Pch.hpp"
#include "HodEngine/Physics2dEditor/ComponentGizmo/Collider2dGizmo.hpp"

#include <HodEngine/Editor/Gizmos/GizmoViewport.hpp>
#include <HodEngine/Game/Components/Node2dComponent.hpp>
#include <HodEngine/Math/Math.hpp>
#include <HodEngine/Math/Matrix4.hpp>
#include <HodEngine/Renderer/RenderView.hpp>
#include <HodEngine/Renderer/ShapeDrawer.hpp>

namespace hod::inline editor
{
	/// @brief
	/// @param collider2d
	/// @param viewport
	/// @param active
	/// @return
	bool Collider2dGizmo::OnDraw(Collider2dComponent& collider2d, GizmoViewport& viewport, bool active)
	{
		if (active == false)
		{
			return false;
		}

		Node2dComponent* node2D = collider2d.GetComponent<Node2dComponent>();
		if (node2D == nullptr)
		{
			return false;
		}

		ColliderGeometry geometry;
		collider2d.GetGeometry(ShapeTransform::FromMatrix(node2D->GetWorldMatrix()), geometry);

		RenderView& renderView = *viewport.GetRenderView();
		const Color color(0.0f, 1.0f, 0.0f, 1.0f);
		for (const ColliderGeometry::Box& box : geometry._boxes)
		{
			Matrix4 matrix = Matrix4::Translation(box._center) * Matrix4::Rotation(DegreeToRadian(box._rotation));
			ShapeDrawer::Rect(renderView, matrix, Vector2::Zero, box._size, color, GizmoViewport::OverlayOrder);
		}
		for (const ColliderGeometry::Circle& circle : geometry._circles)
		{
			ShapeDrawer::Circle(renderView, Matrix4::Identity, circle._center, circle._radius, color, GizmoViewport::OverlayOrder, 64);
		}
		for (const ColliderGeometry::Capsule& capsule : geometry._capsules)
		{
			Matrix4 matrix = Matrix4::Translation(capsule._center) * Matrix4::Rotation(DegreeToRadian(capsule._rotation));
			ShapeDrawer::Capsule(renderView, matrix, Vector2::Zero, capsule._height, capsule._radius, color, GizmoViewport::OverlayOrder, 64);
		}
		for (const ColliderGeometry::Edge& edge : geometry._edges)
		{
			ShapeDrawer::Line(renderView, Matrix4::Identity, edge._start, edge._end, color, GizmoViewport::OverlayOrder);
		}
		return false;
	}
}
