#include "HodEngine/Physics2dEditor/Pch.hpp"
#include "HodEngine/Physics2dEditor/ComponentGizmo/Rigidbody2dGizmo.hpp"

#include <HodEngine/Physics2d/Body.hpp>

namespace hod::inline editor
{
	namespace
	{
		void StopBody(Body body)
		{
			body.SetVelocity(Vector2::Zero);
			body.SetAngularVelocity(0.0f);
		}
	}

	/// @brief
	/// @param rigidbody
	/// @param viewport
	/// @param active
	/// @return
	bool Rigidbody2dGizmo::OnDraw(Rigidbody2dComponent& /*rigidbody*/, GizmoViewport& /*viewport*/, bool /*active*/)
	{
		return false;
	}

	/// @brief
	/// @param rigidbody
	void Rigidbody2dGizmo::OnHeld(Rigidbody2dComponent& rigidbody)
	{
		if (rigidbody.IsDynamic()) // A kinematic one goes to its node through its velocity
		{
			// On its body only, its properties kept. The lock follows its teleports (Body::SetTransform)
			Body body = rigidbody.GetInternalBody();
			StopBody(body);
			body.SetFreezePosition(true, true);
			body.SetFixedRotation(true);
		}
	}

	/// @brief
	/// @param rigidbody
	void Rigidbody2dGizmo::OnReleased(Rigidbody2dComponent& rigidbody)
	{
		Body body = rigidbody.GetInternalBody();
		body.SetFreezePosition(rigidbody.GetFreezePositionX(), rigidbody.GetFreezePositionY());
		body.SetFixedRotation(rigidbody.GetFixedRotation());
		if (rigidbody.IsDynamic())
		{
			StopBody(body);
		}
	}
}
