#include "HodEngine/Physics2d/Pch.hpp"
#include "HodEngine/Physics2d/World.hpp"
#include "HodEngine/Physics2d/Box2dIds.hpp"

#include "HodEngine/Math/Math.hpp"

#include <box2d/box2d.h>

#include <algorithm>

namespace hod::inline physics2d
{
	/// @brief
	World::World()
	: _debugDrawer(*this)
	{
		b2WorldDef worldDef = b2DefaultWorldDef();
		worldDef.gravity.y = -9.8f;
		b2WorldId worldId = b2CreateWorld(&worldDef);
		b2World_SetUserData(worldId, this); // For its bodies and shapes
		_id = FromB2(worldId);
	}

	/// @brief
	World::~World()
	{
		b2DestroyWorld(ToB2World(_id));
	}

	/// @brief
	/// @param listener
	void World::SetListener(WorldListener* listener)
	{
		_listener = listener;
	}

	/// @brief
	/// @return
	DebugDrawer& World::GetDebugDrawer()
	{
		return _debugDrawer;
	}

	/// @brief
	/// @param type
	/// @param position
	/// @param rotation
	/// @return
	Body World::CreateBody(Body::Type type, const Vector2& position, float rotation)
	{
		b2BodyDef bodyDef = b2DefaultBodyDef();
		switch (type)
		{
			case Body::Type::Static: bodyDef.type = b2_staticBody; break;
			case Body::Type::Kinematic: bodyDef.type = b2_kinematicBody; break;
			case Body::Type::Dynamic: bodyDef.type = b2_dynamicBody; break;
		}
		bodyDef.position = {position.GetX(), position.GetY()};
		bodyDef.rotation = b2MakeRot(DegreeToRadian(rotation));
		bodyDef.enableSleep = true;
		bodyDef.isAwake = true;
		bodyDef.isEnabled = false;
		return Body(FromB2(b2CreateBody(ToB2World(_id), &bodyDef)));
	}

	/// @brief
	/// @param body
	/// @param anchor
	/// @param maxForce
	/// @return
	MouseJoint World::CreateMouseJoint(Body body, const Vector2& anchor, float maxForce)
	{
		b2BodyId bodyId = ToB2Body(body._id);
		if (b2Body_IsValid(bodyId) == false)
		{
			return MouseJoint();
		}

		b2WorldId worldId = ToB2World(_id);
		b2BodyId  groundId = ToB2Body(_mouseJointsGround);
		if (b2Body_IsValid(groundId) == false)
		{
			b2BodyDef groundDef = b2DefaultBodyDef();
			groundDef.type = b2_staticBody;
			groundId = b2CreateBody(worldId, &groundDef);
			_mouseJointsGround = FromB2(groundId);
		}

		b2MouseJointDef jointDef = b2DefaultMouseJointDef();
		jointDef.bodyIdA = groundId;
		jointDef.bodyIdB = bodyId;
		jointDef.target = {anchor.GetX(), anchor.GetY()}; // Its point on the body: where the target is at first
		jointDef.hertz = 5.0f;
		jointDef.dampingRatio = 0.7f;
		jointDef.maxForce = maxForce;
		b2JointId jointId = b2CreateMouseJoint(worldId, &jointDef);
		b2Body_SetAwake(bodyId, true);
		return MouseJoint(FromB2(jointId));
	}

	/// @brief
	/// @param point
	/// @param shapes
	void World::QueryPoint(const Vector2& point, Vector<Shape>& shapes) const
	{
		shapes.Clear();

		struct Query
		{
			b2Vec2         _point;
			Vector<Shape>* _shapes;
		};
		Query query {{point.GetX(), point.GetY()}, &shapes};

		auto collect = [](b2ShapeId shapeId, void* context)
		{
			Query* query = static_cast<Query*>(context);
			if (b2Shape_TestPoint(shapeId, query->_point)) // Exactly in it, not only near
			{
				query->_shapes->PushBack(Shape(FromB2(shapeId)));
			}
			return true; // All of them
		};
		b2World_OverlapPoint(ToB2World(_id), query._point, b2Transform_identity, b2DefaultQueryFilter(), collect, &query);
	}

	/// @brief
	/// @param timeStep
	void World::Step(float timeStep)
	{
		b2WorldId worldId = ToB2World(_id);
		b2World_Step(worldId, timeStep, 4);
		if (_listener == nullptr)
		{
			return;
		}

		// Each event checked as it comes: a shape or a body destroyed by a call before it (its exits sent then, EndTouchesOf), or before the
		// step (Box2D's end event for it, sent already)
		b2BodyEvents bodyEvents = b2World_GetBodyEvents(worldId);
		for (int index = 0; index < bodyEvents.moveCount; ++index)
		{
			const b2BodyMoveEvent& moveEvent = bodyEvents.moveEvents[index];
			if (b2Body_IsValid(moveEvent.bodyId))
			{
				Vector2 position(moveEvent.transform.p.x, moveEvent.transform.p.y);
				_listener->OnBodyMoved(Body(FromB2(moveEvent.bodyId)), position, RadianToDegree(b2Rot_GetAngle(moveEvent.transform.q)));
			}
		}

		b2SensorEvents sensorEvents = b2World_GetSensorEvents(worldId);
		for (int index = 0; index < sensorEvents.beginCount; ++index)
		{
			const b2SensorBeginTouchEvent& beginEvent = sensorEvents.beginEvents[index];
			if (b2Shape_IsValid(beginEvent.sensorShapeId) && b2Shape_IsValid(beginEvent.visitorShapeId))
			{
				_listener->OnTriggerBegin({Shape(FromB2(beginEvent.sensorShapeId)), Shape(FromB2(beginEvent.visitorShapeId))});
			}
		}
		for (int index = 0; index < sensorEvents.endCount; ++index)
		{
			const b2SensorEndTouchEvent& endEvent = sensorEvents.endEvents[index];
			if (b2Shape_IsValid(endEvent.sensorShapeId) && b2Shape_IsValid(endEvent.visitorShapeId))
			{
				_listener->OnTriggerEnd({Shape(FromB2(endEvent.sensorShapeId)), Shape(FromB2(endEvent.visitorShapeId))});
			}
		}

		b2ContactEvents contactEvents = b2World_GetContactEvents(worldId);
		for (int index = 0; index < contactEvents.beginCount; ++index)
		{
			const b2ContactBeginTouchEvent& beginEvent = contactEvents.beginEvents[index];
			if (b2Shape_IsValid(beginEvent.shapeIdA) && b2Shape_IsValid(beginEvent.shapeIdB))
			{
				Vector2 normal(beginEvent.manifold.normal.x, beginEvent.manifold.normal.y);
				_listener->OnContactBegin({Shape(FromB2(beginEvent.shapeIdA)), Shape(FromB2(beginEvent.shapeIdB)), normal});
			}
		}
		for (int index = 0; index < contactEvents.endCount; ++index)
		{
			const b2ContactEndTouchEvent& endEvent = contactEvents.endEvents[index];
			if (b2Shape_IsValid(endEvent.shapeIdA) && b2Shape_IsValid(endEvent.shapeIdB))
			{
				_listener->OnContactEnd({Shape(FromB2(endEvent.shapeIdA)), Shape(FromB2(endEvent.shapeIdB)), Vector2::Zero});
			}
		}
	}

	/// @brief
	/// @param shape
	void World::EndTouchesOf(Shape shape)
	{
		if (_listener == nullptr)
		{
			return;
		}

		// Gathered first: the listener may destroy shapes and bodies
		b2ShapeId             shapeId = ToB2Shape(shape._id);
		Vector<b2ContactData> contacts;
		int                   contactCapacity = b2Shape_GetContactCapacity(shapeId);
		if (contactCapacity > 0)
		{
			contacts.Resize(static_cast<uint32_t>(contactCapacity));
			contacts.Resize(static_cast<uint32_t>(b2Shape_GetContactData(shapeId, contacts.Data(), contactCapacity)));
		}

		Vector<b2ShapeId> visitors; // Those in it
		Vector<Shape>     triggers; // Those it is in
		if (b2Shape_IsSensor(shapeId))
		{
			int visitorCapacity = b2Shape_GetSensorCapacity(shapeId);
			if (visitorCapacity > 0)
			{
				visitors.Resize(static_cast<uint32_t>(visitorCapacity));
				visitors.Resize(static_cast<uint32_t>(b2Shape_GetSensorOverlaps(shapeId, visitors.Data(), visitorCapacity)));
			}
		}
		else
		{
			Vector<b2ShapeId> overlaps;
			for (Shape trigger : _triggers)
			{
				b2ShapeId triggerId = ToB2Shape(trigger._id);
				int       overlapCapacity = b2Shape_IsValid(triggerId) ? b2Shape_GetSensorCapacity(triggerId) : 0;
				if (overlapCapacity == 0)
				{
					continue;
				}
				overlaps.Resize(static_cast<uint32_t>(overlapCapacity));
				int overlapCount = b2Shape_GetSensorOverlaps(triggerId, overlaps.Data(), overlapCapacity);
				for (int index = 0; index < overlapCount; ++index)
				{
					if (B2_ID_EQUALS(overlaps[index], shapeId))
					{
						triggers.PushBack(trigger);
						break;
					}
				}
			}
		}

		for (const b2ContactData& contact : contacts)
		{
			if (contact.manifold.pointCount > 0 && b2Shape_IsValid(contact.shapeIdA) && b2Shape_IsValid(contact.shapeIdB))
			{
				Vector2 normal(contact.manifold.normal.x, contact.manifold.normal.y);
				_listener->OnContactEnd({Shape(FromB2(contact.shapeIdA)), Shape(FromB2(contact.shapeIdB)), normal});
			}
		}
		for (b2ShapeId visitorId : visitors)
		{
			if (shape.IsValid() && b2Shape_IsValid(visitorId))
			{
				_listener->OnTriggerEnd({shape, Shape(FromB2(visitorId))});
			}
		}
		for (Shape trigger : triggers)
		{
			if (shape.IsValid() && trigger.IsValid())
			{
				_listener->OnTriggerEnd({trigger, shape});
			}
		}
	}

	/// @brief
	/// @param trigger
	void World::AddTrigger(Shape trigger)
	{
		_triggers.PushBack(trigger);
	}

	/// @brief
	/// @param trigger
	void World::RemoveTrigger(Shape trigger)
	{
		auto it = std::find(_triggers.Begin(), _triggers.End(), trigger);
		if (it != _triggers.End())
		{
			_triggers.Erase(it);
		}
	}
}
