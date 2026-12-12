#include "HodEngine/Physics2d/Pch.hpp"
#include "HodEngine/Physics2d/Body.hpp"
#include "HodEngine/Physics2d/Box2dIds.hpp"
#include "HodEngine/Physics2d/World.hpp"
#include "HodEngine/Physics2d/Shape.hpp"

#include "HodEngine/Core/Math.hpp"
#include "HodEngine/Math/Math.hpp"

#include <box2d/box2d.h>

#include <cmath>

namespace hod::inline physics2d
{
	namespace
	{
		/// @brief The joint of a frozen position (Body::SetFreezePosition), told apart by its user data
		char positionLockMarker;

		/// @return The static body without shapes its position is locked to, null if it is free
		b2BodyId FindPositionLock(b2BodyId bodyId)
		{
			int jointCount = b2Body_GetJointCount(bodyId);
			if (jointCount == 0)
			{
				return b2_nullBodyId;
			}
			Vector<b2JointId> joints;
			joints.Resize(static_cast<uint32_t>(jointCount));
			jointCount = b2Body_GetJoints(bodyId, joints.Data(), jointCount);
			for (int index = 0; index < jointCount; ++index)
			{
				if (b2Joint_GetUserData(joints[index]) == &positionLockMarker)
				{
					return b2Joint_GetBodyA(joints[index]);
				}
			}
			return b2_nullBodyId;
		}

		void DestroyPositionLock(b2BodyId bodyId)
		{
			b2BodyId lockId = FindPositionLock(bodyId);
			if (b2Body_IsValid(lockId))
			{
				b2DestroyBody(lockId); // Its joint with it
			}
		}

		b2ShapeDef MakeShapeDef(bool isTrigger)
		{
			b2ShapeDef shapeDef = b2DefaultShapeDef();
			shapeDef.isSensor = isTrigger;
			shapeDef.restitution = 0.0f;
			shapeDef.enableContactEvents = true;
			return shapeDef;
		}
	}

	/// @brief
	/// @param id
	Body::Body(uint64_t id)
	: _id(id)
	{
	}

	/// @brief
	/// @return
	bool Body::IsValid() const
	{
		return b2Body_IsValid(ToB2Body(_id));
	}

	/// @brief
	void Body::Destroy()
	{
		b2BodyId bodyId = ToB2Body(_id);
		if (b2Body_IsValid(bodyId) == false)
		{
			return;
		}

		// Each shape on its own: the exits of what it touches sent while the body is whole
		int shapeCount = b2Body_GetShapeCount(bodyId);
		if (shapeCount > 0)
		{
			Vector<b2ShapeId> shapes;
			shapes.Resize(static_cast<uint32_t>(shapeCount));
			shapeCount = b2Body_GetShapes(bodyId, shapes.Data(), shapeCount);
			for (int index = 0; index < shapeCount; ++index)
			{
				Shape(FromB2(shapes[index])).Destroy();
			}
		}

		if (b2Body_IsValid(bodyId)) // A listener may have destroyed it
		{
			DestroyPositionLock(bodyId);
			b2DestroyBody(bodyId);
		}
	}

	/// @brief
	/// @param userData
	void Body::SetUserData(void* userData)
	{
		if (IsValid())
		{
			b2Body_SetUserData(ToB2Body(_id), userData);
		}
	}

	/// @brief
	/// @return
	void* Body::GetUserData() const
	{
		return IsValid() ? b2Body_GetUserData(ToB2Body(_id)) : nullptr;
	}

	/// @brief
	/// @return
	Shape Body::AddEdgeShape(bool isTrigger, const Vector2& start, const Vector2& end)
	{
		if (IsValid() == false)
		{
			return Shape();
		}
		b2ShapeDef shapeDef = MakeShapeDef(isTrigger);
		b2Segment  segment {{start.GetX(), start.GetY()}, {end.GetX(), end.GetY()}};
		Shape      shape(FromB2(b2CreateSegmentShape(ToB2Body(_id), &shapeDef, &segment)));
		if (isTrigger)
		{
			static_cast<World*>(b2World_GetUserData(b2Body_GetWorld(ToB2Body(_id))))->AddTrigger(shape);
		}
		return shape;
	}

	/// @brief
	/// @return
	Shape Body::AddCircleShape(bool isTrigger, const Vector2& position, float radius)
	{
		if (IsValid() == false)
		{
			return Shape();
		}
		b2ShapeDef shapeDef = MakeShapeDef(isTrigger);
		b2Circle   circle {{position.GetX(), position.GetY()}, radius};
		Shape      shape(FromB2(b2CreateCircleShape(ToB2Body(_id), &shapeDef, &circle)));
		if (isTrigger)
		{
			static_cast<World*>(b2World_GetUserData(b2Body_GetWorld(ToB2Body(_id))))->AddTrigger(shape);
		}
		return shape;
	}

	/// @brief
	/// @return
	Shape Body::AddCapsuleShape(bool isTrigger, const Vector2& position, float height, float radius, float angle)
	{
		if (IsValid() == false)
		{
			return Shape();
		}
		// Its centers along its y axis turned by angle, the round ends in its height
		float  halfSegment = Max(height * 0.5f - radius, 0.0f);
		b2Vec2 axis = b2RotateVector(b2MakeRot(DegreeToRadian(angle)), {0.0f, halfSegment});

		b2ShapeDef shapeDef = MakeShapeDef(isTrigger);
		b2Capsule  capsule {{position.GetX() + axis.x, position.GetY() + axis.y}, {position.GetX() - axis.x, position.GetY() - axis.y}, radius};
		Shape      shape(FromB2(b2CreateCapsuleShape(ToB2Body(_id), &shapeDef, &capsule)));
		if (isTrigger)
		{
			static_cast<World*>(b2World_GetUserData(b2Body_GetWorld(ToB2Body(_id))))->AddTrigger(shape);
		}
		return shape;
	}

	/// @brief
	/// @return
	Shape Body::AddBoxShape(bool isTrigger, const Vector2& position, const Vector2& size, float angle)
	{
		if (IsValid() == false)
		{
			return Shape();
		}
		b2ShapeDef shapeDef = MakeShapeDef(isTrigger);
		b2Polygon  polygon = b2MakeOffsetBox(size.GetX() * 0.5f, size.GetY() * 0.5f, {position.GetX(), position.GetY()}, b2MakeRot(DegreeToRadian(angle)));
		Shape      shape(FromB2(b2CreatePolygonShape(ToB2Body(_id), &shapeDef, &polygon)));
		if (isTrigger)
		{
			static_cast<World*>(b2World_GetUserData(b2Body_GetWorld(ToB2Body(_id))))->AddTrigger(shape);
		}
		return shape;
	}

	/// @brief
	/// @return
	Shape Body::AddConvexShape(bool isTrigger, const Vector<Vector2>& points)
	{
		if (IsValid() == false || points.Size() < 3 || points.Size() > B2_MAX_POLYGON_VERTICES)
		{
			return Shape();
		}
		static_assert(sizeof(b2Vec2) == sizeof(Vector2));
		b2Hull hull = b2ComputeHull(reinterpret_cast<const b2Vec2*>(points.Data()), static_cast<int>(points.Size()));
		if (hull.count == 0)
		{
			return Shape(); // Aligned, too close
		}
		b2ShapeDef shapeDef = MakeShapeDef(isTrigger);
		b2Polygon  polygon = b2MakePolygon(&hull, 0.0f);
		Shape      shape(FromB2(b2CreatePolygonShape(ToB2Body(_id), &shapeDef, &polygon)));
		if (isTrigger)
		{
			static_cast<World*>(b2World_GetUserData(b2Body_GetWorld(ToB2Body(_id))))->AddTrigger(shape);
		}
		return shape;
	}

	/// @brief
	/// @return
	uint32_t Body::GetShapeCount() const
	{
		return IsValid() ? static_cast<uint32_t>(b2Body_GetShapeCount(ToB2Body(_id))) : 0;
	}

	/// @brief
	/// @param enabled
	void Body::SetEnabled(bool enabled)
	{
		if (IsValid() == false)
		{
			return;
		}
		if (enabled)
		{
			b2Body_Enable(ToB2Body(_id));
		}
		else
		{
			b2Body_Disable(ToB2Body(_id));
		}
	}

	/// @brief
	/// @param position
	/// @param angle
	void Body::SetTransform(const Vector2& position, float angle)
	{
		b2BodyId bodyId = ToB2Body(_id);
		if (b2Body_IsValid(bodyId) == false)
		{
			return;
		}

		// Given each fixed step (the node's transform, the body's own most of the time): only a real move teleports it, and wakes it with
		// what touches it (a body put to sleep, or one asleep on it, wouldn't see it otherwise). The tolerances absorb the round trip through
		// the node (degrees, Box2D's approximated angles)
		b2Transform current = b2Body_GetTransform(bodyId);
		float       angleDelta = std::remainder(angle - RadianToDegree(b2Rot_GetAngle(current.q)), 360.0f);
		if (std::abs(position.GetX() - current.p.x) < 1e-4f && std::abs(position.GetY() - current.p.y) < 1e-4f && std::abs(angleDelta) < 0.05f)
		{
			return;
		}

		b2Body_SetTransform(bodyId, {position.GetX(), position.GetY()}, b2MakeRot(DegreeToRadian(angle)));
		b2BodyId lockId = FindPositionLock(bodyId);
		if (b2Body_IsValid(lockId))
		{
			b2Body_SetTransform(lockId, {position.GetX(), position.GetY()}, b2Rot_identity); // The lock follows
		}

		WakeUpWithContacts();
	}

	/// @brief
	/// @param position
	/// @param angle
	/// @param timeStep
	void Body::MoveTo(const Vector2& position, float angle, float timeStep)
	{
		b2BodyId bodyId = ToB2Body(_id);
		if (b2Body_IsValid(bodyId) == false || timeStep <= 0.0f)
		{
			return;
		}

		b2Transform current = b2Body_GetTransform(bodyId);
		Vector2     move(position.GetX() - current.p.x, position.GetY() - current.p.y);
		float       angleDelta = std::remainder(angle - RadianToDegree(b2Rot_GetAngle(current.q)), 360.0f);

		// Same tolerances as SetTransform: the round trip through the node isn't a move
		if (std::abs(move.GetX()) < 1e-4f && std::abs(move.GetY()) < 1e-4f)
		{
			move = Vector2::Zero;
		}
		if (std::abs(angleDelta) < 0.05f)
		{
			angleDelta = 0.0f;
		}

		b2Body_SetLinearVelocity(bodyId, {move.GetX() / timeStep, move.GetY() / timeStep});
		b2Body_SetAngularVelocity(bodyId, DegreeToRadian(angleDelta) / timeStep);
		if (move != Vector2::Zero || angleDelta != 0.0f)
		{
			WakeUpWithContacts();
		}
	}

	/// @brief
	void Body::WakeUpWithContacts()
	{
		b2BodyId bodyId = ToB2Body(_id);
		if (b2Body_GetType(bodyId) != b2_staticBody)
		{
			b2Body_SetAwake(bodyId, true);
		}

		int contactCapacity = b2Body_GetContactCapacity(bodyId);
		if (contactCapacity == 0)
		{
			return;
		}

		Vector<b2ContactData> contacts;
		contacts.Resize(static_cast<uint32_t>(contactCapacity));
		int contactCount = b2Body_GetContactData(bodyId, contacts.Data(), contactCapacity);
		for (int index = 0; index < contactCount; ++index)
		{
			for (b2ShapeId shapeId : {contacts[index].shapeIdA, contacts[index].shapeIdB})
			{
				b2BodyId otherId = b2Shape_GetBody(shapeId);
				if (B2_ID_EQUALS(otherId, bodyId) == false && b2Body_GetType(otherId) != b2_staticBody)
				{
					b2Body_SetAwake(otherId, true);
				}
			}
		}
	}

	/// @brief
	/// @return
	Vector2 Body::GetPosition() const
	{
		if (IsValid() == false)
		{
			return Vector2::Zero;
		}
		b2Vec2 position = b2Body_GetPosition(ToB2Body(_id));
		return Vector2(position.x, position.y);
	}

	/// @brief
	/// @return
	float Body::GetRotation() const
	{
		return IsValid() ? RadianToDegree(b2Rot_GetAngle(b2Body_GetRotation(ToB2Body(_id)))) : 0.0f;
	}

	/// @brief
	/// @param velocity
	void Body::SetVelocity(const Vector2& velocity)
	{
		if (IsValid())
		{
			b2Body_SetLinearVelocity(ToB2Body(_id), {velocity.GetX(), velocity.GetY()});
		}
	}

	/// @brief
	/// @return
	Vector2 Body::GetVelocity() const
	{
		if (IsValid() == false)
		{
			return Vector2::Zero;
		}
		b2Vec2 velocity = b2Body_GetLinearVelocity(ToB2Body(_id));
		return Vector2(velocity.x, velocity.y);
	}

	/// @brief
	/// @param angularVelocity
	void Body::SetAngularVelocity(float angularVelocity)
	{
		if (IsValid())
		{
			b2Body_SetAngularVelocity(ToB2Body(_id), DegreeToRadian(angularVelocity));
		}
	}

	/// @brief
	/// @return
	float Body::GetAngularVelocity() const
	{
		return IsValid() ? RadianToDegree(b2Body_GetAngularVelocity(ToB2Body(_id))) : 0.0f;
	}

	/// @brief
	/// @param force
	void Body::AddForce(const Vector2& force)
	{
		if (IsValid())
		{
			b2Body_ApplyForceToCenter(ToB2Body(_id), {force.GetX(), force.GetY()}, true);
		}
	}

	/// @brief
	/// @param impulse
	void Body::AddImpulse(const Vector2& impulse)
	{
		if (IsValid())
		{
			b2Body_ApplyLinearImpulseToCenter(ToB2Body(_id), {impulse.GetX(), impulse.GetY()}, true);
		}
	}

	/// @brief
	/// @return
	float Body::GetMass() const
	{
		return IsValid() ? b2Body_GetMass(ToB2Body(_id)) : 0.0f;
	}

	/// @brief
	/// @return
	Body::Type Body::GetType() const
	{
		if (IsValid() == false)
		{
			return Type::Static;
		}
		switch (b2Body_GetType(ToB2Body(_id)))
		{
			case b2_kinematicBody: return Type::Kinematic;
			case b2_dynamicBody: return Type::Dynamic;
			default: return Type::Static;
		}
	}

	/// @brief
	/// @param type
	void Body::SetType(Type type)
	{
		if (IsValid() == false)
		{
			return;
		}
		b2BodyType b2Type = b2_staticBody;
		switch (type)
		{
			case Type::Static: b2Type = b2_staticBody; break;
			case Type::Kinematic: b2Type = b2_kinematicBody; break;
			case Type::Dynamic: b2Type = b2_dynamicBody; break;
		}
		b2Body_SetType(ToB2Body(_id), b2Type);
		b2Body_SetAwake(ToB2Body(_id), true);
	}

	/// @brief
	/// @return
	float Body::GetGravityScale() const
	{
		return IsValid() ? b2Body_GetGravityScale(ToB2Body(_id)) : 0.0f;
	}

	/// @brief
	/// @param gravityScale
	void Body::SetGravityScale(float gravityScale)
	{
		if (IsValid())
		{
			b2Body_SetGravityScale(ToB2Body(_id), gravityScale);
		}
	}

	/// @brief
	/// @return
	bool Body::IsFixedRotation() const
	{
		return IsValid() && b2Body_IsFixedRotation(ToB2Body(_id));
	}

	/// @brief
	/// @param fixedRotation
	void Body::SetFixedRotation(bool fixedRotation)
	{
		if (IsValid())
		{
			b2Body_SetFixedRotation(ToB2Body(_id), fixedRotation);
		}
	}

	/// @brief
	/// @param x
	/// @param y
	void Body::SetFreezePosition(bool x, bool y)
	{
		b2BodyId bodyId = ToB2Body(_id);
		if (b2Body_IsValid(bodyId) == false)
		{
			return;
		}

		DestroyPositionLock(bodyId);
		if (x == false && y == false)
		{
			return;
		}

		// A joint to a static body without shapes, moved along with the body (SetTransform). A wheel joint without spring for one axis (a
		// line, rotation free), a revolute joint for both (a point, rotation free)
		b2WorldId worldId = b2Body_GetWorld(bodyId);
		b2BodyDef lockBodyDef = b2DefaultBodyDef();
		lockBodyDef.type = b2_staticBody;
		lockBodyDef.position = b2Body_GetPosition(bodyId);
		b2BodyId lockId = b2CreateBody(worldId, &lockBodyDef);

		b2JointId jointId;
		if (x && y)
		{
			b2RevoluteJointDef jointDef = b2DefaultRevoluteJointDef();
			jointDef.bodyIdA = lockId;
			jointDef.bodyIdB = bodyId;
			jointId = b2CreateRevoluteJoint(worldId, &jointDef);
		}
		else
		{
			b2WheelJointDef jointDef = b2DefaultWheelJointDef();
			jointDef.bodyIdA = lockId;
			jointDef.bodyIdB = bodyId;
			jointDef.localAxisA = x ? b2Vec2 {0.0f, 1.0f} : b2Vec2 {1.0f, 0.0f}; // The free axis
			jointDef.enableSpring = false;
			jointId = b2CreateWheelJoint(worldId, &jointDef);
		}
		b2Joint_SetUserData(jointId, &positionLockMarker);
		b2Body_SetAwake(bodyId, true);
	}

	/// @brief
	/// @param continuousCollision
	void Body::SetContinuousCollision(bool continuousCollision)
	{
		if (IsValid())
		{
			b2Body_SetBullet(ToB2Body(_id), continuousCollision);
		}
	}
}
