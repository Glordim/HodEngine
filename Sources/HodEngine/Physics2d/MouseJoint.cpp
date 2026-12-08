#include "HodEngine/Physics2d/Pch.hpp"
#include "HodEngine/Physics2d/MouseJoint.hpp"
#include "HodEngine/Physics2d/Box2dIds.hpp"

#include <box2d/box2d.h>

namespace hod::inline physics2d
{
	/// @brief
	/// @param id
	MouseJoint::MouseJoint(uint64_t id)
	: _id(id)
	{
	}

	/// @brief
	/// @return
	bool MouseJoint::IsValid() const
	{
		return b2Joint_IsValid(ToB2Joint(_id));
	}

	/// @brief
	void MouseJoint::Destroy()
	{
		if (IsValid())
		{
			b2DestroyJoint(ToB2Joint(_id));
		}
	}

	/// @brief
	/// @param target
	void MouseJoint::SetTarget(const Vector2& target)
	{
		if (IsValid())
		{
			b2JointId jointId = ToB2Joint(_id);
			b2MouseJoint_SetTarget(jointId, {target.GetX(), target.GetY()});
			b2Joint_WakeBodies(jointId); // Asleep, it wouldn't follow
		}
	}

	/// @brief
	/// @return
	Vector2 MouseJoint::GetTarget() const
	{
		if (IsValid() == false)
		{
			return Vector2::Zero;
		}
		b2Vec2 target = b2MouseJoint_GetTarget(ToB2Joint(_id));
		return Vector2(target.x, target.y);
	}

	/// @brief
	/// @return
	Body MouseJoint::GetBody() const
	{
		return IsValid() ? Body(FromB2(b2Joint_GetBodyB(ToB2Joint(_id)))) : Body();
	}

	/// @brief
	/// @return
	Vector2 MouseJoint::GetAnchor() const
	{
		if (IsValid() == false)
		{
			return Vector2::Zero;
		}
		b2JointId jointId = ToB2Joint(_id);
		b2Vec2    anchor = b2Body_GetWorldPoint(b2Joint_GetBodyB(jointId), b2Joint_GetLocalAnchorB(jointId));
		return Vector2(anchor.x, anchor.y);
	}

	/// @brief
	/// @param maxForce
	void MouseJoint::SetMaxForce(float maxForce)
	{
		if (IsValid())
		{
			b2MouseJoint_SetMaxForce(ToB2Joint(_id), maxForce);
		}
	}

	/// @brief
	/// @return
	float MouseJoint::GetMaxForce() const
	{
		return IsValid() ? b2MouseJoint_GetMaxForce(ToB2Joint(_id)) : 0.0f;
	}
}
