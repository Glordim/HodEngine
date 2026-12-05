#include "HodEngine/Physics/Pch.hpp"
#include "HodEngine/Physics/Box2d/Box2dBody.hpp"
#include "HodEngine/Physics/Box2d/Box2dCollider.hpp"
#include "HodEngine/Physics/Box2d/Box2dWorld.hpp"

#include <HodEngine/Core/Math.hpp>
#include <HodEngine/Math/Math.hpp>

#include <box2d/box2d.h>

namespace hod::inline physics
{
	/// @brief
	/// @param body
	Box2dCollider::Box2dCollider(Body* body, bool isTrigger)
	: Collider(body)
	{
		/*
		b2Segment segment;
		segment.point1 = { 0.0f, 0.0f };
		segment.point2 = { 1.0f, 0.0f };
		*/

		b2ShapeDef shapeDef = b2DefaultShapeDef();
		shapeDef.isSensor = isTrigger;
		shapeDef.restitution = 0.0f;
		shapeDef.enableContactEvents = true;
		shapeDef.enableHitEvents = true;
		// shapeDef.density = 1.0f;
		// shapeDef.friction = 0.0f;
		//_shape = b2CreateSegmentShape(static_cast<Box2dBody*>(body)->GetB2Actor(), &shapeDef, &segment);

		b2Circle circle;
		circle.center = {0.0f, 0.0f};
		circle.radius = 0.5f;

		_shape = b2CreateCircleShape(static_cast<Box2dBody*>(body)->GetB2Actor(), &shapeDef, &circle);

		b2Shape_SetUserData(_shape, this);
	}

	/// @brief
	Box2dCollider::~Box2dCollider()
	{
		if (b2Shape_IsValid(_shape) == false)
		{
			return; // Its body destroyed with it
		}

		// The exits of what it touches, sent while both sides are there
		if (Box2dWorld* world = static_cast<Box2dWorld*>(b2World_GetUserData(b2Shape_GetWorld(_shape))))
		{
			world->EndTouchesOf(_shape);
		}
		if (b2Shape_IsValid(_shape))
		{
			b2DestroyShape(_shape, true);
		}
	}

	/// @brief
	/// @param startPosition
	/// @param endPosition
	void Box2dCollider::SetAsEdge(const Vector2& startPosition, const Vector2& endPosition)
	{
		b2Segment segment;
		segment.point1 = {startPosition.GetX(), startPosition.GetY()};
		segment.point2 = {endPosition.GetX(), endPosition.GetY()};

		b2Shape_SetSegment(_shape, &segment);
	}

	/// @brief
	/// @param position
	/// @param radius
	void Box2dCollider::SetAsCircleShape(const Vector2& position, float radius)
	{
		b2Circle circle;
		circle.center = {position.GetX(), position.GetY()};
		circle.radius = radius;

		b2Shape_SetCircle(_shape, &circle);
	}

	/// @brief
	/// @param position
	/// @param Size
	/// @param angle
	/// @param density
	void Box2dCollider::SetAsBoxShape(const Vector2& position, const Vector2& Size, float angle)
	{
		b2Polygon polygon = b2MakeOffsetBox(Size.GetX() * 0.5f, Size.GetY() * 0.5f, {position.GetX(), position.GetY()}, b2MakeRot(DegreeToRadian(angle)));
		b2Shape_SetPolygon(_shape, &polygon);
	}

	/// @brief
	/// @param position
	/// @param Size
	/// @param angle
	/// @param density
	void Box2dCollider::SetAsCapsuleShape(const Vector2& position, float height, float radius, float angle)
	{
		// Its centers along its y axis turned by angle, the round ends in its height
		float  halfSegment = Max(height * 0.5f - radius, 0.0f);
		b2Vec2 axis = b2RotateVector(b2MakeRot(DegreeToRadian(angle)), {0.0f, halfSegment});

		b2Capsule capsule;
		capsule.center1 = {position.GetX() + axis.x, position.GetY() + axis.y};
		capsule.center2 = {position.GetX() - axis.x, position.GetY() - axis.y};
		capsule.radius = radius;
		b2Shape_SetCapsule(_shape, &capsule);
	}

	/// @brief
	/// @param vertices
	void Box2dCollider::SetAsConvexShape(const Vector<Vector2>& vertices)
	{
		/*
		b2Polygon polygon = b2MakeBox(Size.GetX(), Size.GetY());
		polygon.centroid = { position.GetX(), position.GetY() };

		b2Shape_SetPolygon(_shape, &polygon);
		*/

		(void)vertices; // TODO
	}

	/// @brief
	/// @param bounciness
	void Box2dCollider::SetBounciness(float bounciness)
	{
		b2Shape_SetRestitution(_shape, bounciness);
	}

	/// @brief
	/// @param friction
	void Box2dCollider::SetFriction(float friction)
	{
		b2Shape_SetFriction(_shape, friction);
	}

	/// @brief
	/// @param density
	void Box2dCollider::SetDensity(float density)
	{
		b2Shape_SetDensity(_shape, density, true);
	}

	b2ShapeId Box2dCollider::GetShapeId() const
	{
		return _shape;
	}
}
