#include "HodEngine/Physics/Pch.hpp"
#include "HodEngine/Physics/Box2d/Box2dBody.hpp"
#include "HodEngine/Physics/Box2d/Box2dCollider.hpp"
#include "HodEngine/Physics/Box2d/Box2dDebugDrawer.hpp"
#include "HodEngine/Physics/Box2d/Box2dWorld.hpp"

#include "HodEngine/Math/Math.hpp"

#include <box2d/box2d.h>

namespace hod::inline physics
{
	/// @brief
	/// @param body
	Box2dWorld::Box2dWorld()
	: World()
	{
		b2WorldDef worldDef = b2DefaultWorldDef();
		worldDef.gravity.y = -9.8f;
		_worldId = b2CreateWorld(&worldDef);
		b2World_SetUserData(_worldId, this); // For its shapes' destruction (EndTouchesOf)

		_debugDrawer = DefaultAllocator::GetInstance().New<Box2dDebugDrawer>();
	}

	/// @brief
	Box2dWorld::~Box2dWorld()
	{
		_clearing = true;
		Clear();

		DefaultAllocator::GetInstance().Delete(_debugDrawer);
		_debugDrawer = nullptr;

		b2DestroyWorld(_worldId);
	}

	/// @brief
	/// @return
	Body* Box2dWorld::CreateBody(Body::Type type, const Vector2& position, float rotation)
	{
		b2BodyDef bodyDef = b2DefaultBodyDef();
		bodyDef.type = static_cast<b2BodyType>(type);
		bodyDef.position = {position.GetX(), position.GetY()};
		bodyDef.rotation = b2MakeRot(rotation);
		bodyDef.enableSleep = true;
		bodyDef.isAwake = true;
		bodyDef.fixedRotation = false; // Body::SetFixedRotation
		bodyDef.isEnabled = false;
		b2BodyId bodyId = b2CreateBody(_worldId, &bodyDef);

		b2MassData myMassData;
		myMassData.mass = 10.0f;
		myMassData.center = {0.0f, 0.0f};
		myMassData.rotationalInertia = 100.0f;
		b2Body_SetMassData(bodyId, myMassData);

		Box2dBody* body = DefaultAllocator::GetInstance().New<Box2dBody>(bodyId);

		b2Body_ApplyMassFromShapes(bodyId);

		_bodies.push_back(body);

		return body;
	}

	/// @brief
	/// @param body
	void Box2dWorld::DeleteBody(Body* body)
	{
		auto it = std::find(_bodies.Begin(), _bodies.End(), body);
		if (it != _bodies.End())
		{
			_bodies.Erase(it); // todo swap and popback ?
			b2BodyId bodyId = static_cast<Box2dBody*>(body)->GetB2Actor();
			body->ClearAllShapes(); // Their exit events while the body is whole
			DefaultAllocator::GetInstance().Delete(body);
			b2DestroyBody(bodyId);
		}
	}

	/// @brief
	/// @param dt
	void Box2dWorld::Update(float dt)
	{
		b2World_Step(_worldId, dt, 4);

		// Each event read checking its shapes and bodies: one destroyed by a callback of an event before it (its exits sent then,
		// EndTouchesOf), or destroyed before the step (Box2D's end event for it, sent already)
		b2BodyEvents bodyEvents = b2World_GetBodyEvents(_worldId);
		for (int32_t index = 0; index < bodyEvents.moveCount; ++index)
		{
			const b2BodyMoveEvent& moveEvent = bodyEvents.moveEvents[index];
			if (b2Body_IsValid(moveEvent.bodyId) == false)
			{
				continue;
			}

			Box2dBody* body = static_cast<Box2dBody*>(moveEvent.userData);
			Vector2    position(moveEvent.transform.p.x, moveEvent.transform.p.y);
			float      angle = RadianToDegree(b2Rot_GetAngle(moveEvent.transform.q));
			body->GetMoveEventCallback()(position, angle);
		}

		b2SensorEvents sensorEvents = b2World_GetSensorEvents(_worldId);
		for (int32_t index = 0; index < sensorEvents.beginCount; ++index)
		{
			const b2SensorBeginTouchEvent& beginEvent = sensorEvents.beginEvents[index];
			DispatchTrigger(beginEvent.sensorShapeId, beginEvent.visitorShapeId, true);
		}
		for (int32_t index = 0; index < sensorEvents.endCount; ++index)
		{
			const b2SensorEndTouchEvent& endEvent = sensorEvents.endEvents[index];
			DispatchTrigger(endEvent.sensorShapeId, endEvent.visitorShapeId, false);
		}

		b2ContactEvents contactEvents = b2World_GetContactEvents(_worldId);
		for (int32_t index = 0; index < contactEvents.beginCount; ++index)
		{
			const b2ContactBeginTouchEvent& beginEvent = contactEvents.beginEvents[index];
			if (b2Shape_IsValid(beginEvent.shapeIdA) == false || b2Shape_IsValid(beginEvent.shapeIdB) == false)
			{
				continue;
			}

			b2ContactData contactData[10];
			int           contactCount = b2Shape_GetContactData(beginEvent.shapeIdA, contactData, 10);
			for (int contactIndex = 0; contactIndex < contactCount; ++contactIndex)
			{
				b2ContactData& data = contactData[contactIndex];

				if (data.shapeIdA.index1 == beginEvent.shapeIdA.index1 && data.shapeIdB.index1 == beginEvent.shapeIdB.index1)
				{
					DispatchCollision(beginEvent.shapeIdA, beginEvent.shapeIdB, Vector2(data.manifold.normal.x, data.manifold.normal.y), true);
					break;
				}
			}
		}
		for (int32_t index = 0; index < contactEvents.endCount; ++index)
		{
			const b2ContactEndTouchEvent& endEvent = contactEvents.endEvents[index];
			DispatchCollision(endEvent.shapeIdA, endEvent.shapeIdB, Vector2::Zero, false); // TODO normal ?
		}
	}

	/// @brief
	/// @param shapeA
	/// @param shapeB
	/// @param normal
	/// @param enter
	void Box2dWorld::DispatchCollision(b2ShapeId shapeA, b2ShapeId shapeB, const Vector2& normal, bool enter)
	{
		if (b2Shape_IsValid(shapeA) == false || b2Shape_IsValid(shapeB) == false)
		{
			return;
		}

		Collision  collision {*static_cast<Collider*>(b2Shape_GetUserData(shapeA)), *static_cast<Collider*>(b2Shape_GetUserData(shapeB)), normal};
		Box2dBody* bodyA = static_cast<Box2dBody*>(b2Body_GetUserData(b2Shape_GetBody(shapeA)));
		Box2dBody* bodyB = static_cast<Box2dBody*>(b2Body_GetUserData(b2Shape_GetBody(shapeB)));
		(enter ? bodyA->GetCollisionEnterCallback() : bodyA->GetCollisionExitCallback())(collision);
		if (bodyB != bodyA && b2Shape_IsValid(shapeA) && b2Shape_IsValid(shapeB))
		{
			(enter ? bodyB->GetCollisionEnterCallback() : bodyB->GetCollisionExitCallback())(collision);
		}
	}

	/// @brief
	/// @param sensor
	/// @param visitor
	/// @param enter
	void Box2dWorld::DispatchTrigger(b2ShapeId sensor, b2ShapeId visitor, bool enter)
	{
		if (b2Shape_IsValid(sensor) == false || b2Shape_IsValid(visitor) == false)
		{
			return;
		}

		Collider&  sensorCollider = *static_cast<Collider*>(b2Shape_GetUserData(sensor));
		Collider&  visitorCollider = *static_cast<Collider*>(b2Shape_GetUserData(visitor));
		Box2dBody* sensorBody = static_cast<Box2dBody*>(b2Body_GetUserData(b2Shape_GetBody(sensor)));
		Box2dBody* visitorBody = static_cast<Box2dBody*>(b2Body_GetUserData(b2Shape_GetBody(visitor)));
		(enter ? sensorBody->GetTriggerEnterCallback() : sensorBody->GetTriggerExitCallback())(sensorCollider, visitorCollider);
		if (b2Shape_IsValid(sensor) && b2Shape_IsValid(visitor))
		{
			(enter ? visitorBody->GetTriggerEnterCallback() : visitorBody->GetTriggerExitCallback())(visitorCollider, sensorCollider);
		}
	}

	/// @brief
	/// @param shape
	void Box2dWorld::EndTouchesOf(b2ShapeId shape)
	{
		if (_clearing)
		{
			return;
		}

		// Gathered first: the callbacks may destroy shapes and bodies
		Vector<b2ContactData> contacts;
		int                   contactCapacity = b2Shape_GetContactCapacity(shape);
		if (contactCapacity > 0)
		{
			contacts.Resize(contactCapacity);
			contacts.Resize(b2Shape_GetContactData(shape, contacts.Data(), contactCapacity));
		}

		Vector<b2ShapeId> sensors; // Those it is in
		Vector<b2ShapeId> visitors; // Those in it
		if (b2Shape_IsSensor(shape))
		{
			int sensorCapacity = b2Shape_GetSensorCapacity(shape);
			if (sensorCapacity > 0)
			{
				visitors.Resize(sensorCapacity);
				visitors.Resize(b2Shape_GetSensorOverlaps(shape, visitors.Data(), sensorCapacity));
			}
		}
		else
		{
			Vector<b2ShapeId> overlaps;
			for (Body* body : _bodies)
			{
				for (Collider* collider : body->GetShapes())
				{
					b2ShapeId sensor = static_cast<Box2dCollider*>(collider)->GetShapeId();
					if (b2Shape_IsValid(sensor) == false || b2Shape_IsSensor(sensor) == false)
					{
						continue;
					}
					int sensorCapacity = b2Shape_GetSensorCapacity(sensor);
					overlaps.Resize(sensorCapacity);
					int overlapCount = sensorCapacity > 0 ? b2Shape_GetSensorOverlaps(sensor, overlaps.Data(), sensorCapacity) : 0;
					for (int overlapIndex = 0; overlapIndex < overlapCount; ++overlapIndex)
					{
						if (B2_ID_EQUALS(overlaps[overlapIndex], shape))
						{
							sensors.PushBack(sensor);
							break;
						}
					}
				}
			}
		}

		for (const b2ContactData& contact : contacts)
		{
			if (contact.manifold.pointCount > 0)
			{
				DispatchCollision(contact.shapeIdA, contact.shapeIdB, Vector2(contact.manifold.normal.x, contact.manifold.normal.y), false);
			}
		}
		for (b2ShapeId visitor : visitors)
		{
			DispatchTrigger(shape, visitor, false);
		}
		for (b2ShapeId sensor : sensors)
		{
			DispatchTrigger(sensor, shape, false);
		}
	}

	/// @brief
	/// @param origin
	/// @param dir
	/// @param distance
	/// @param result
	/// @return
	bool Box2dWorld::Raycast(const Vector2& origin, const Vector2& dir, float distance, RaycastResult& result)
	{
		// TODO
		//_world->RayCast();
		(void)origin;
		(void)dir;
		(void)distance;
		(void)result;
		return false;
	}

	/// @brief
	/// @return
	b2WorldId Box2dWorld::GetWorldId() const
	{
		return _worldId;
	}

	/// @brief
	/// @param shapeId
	/// @return
	Box2dCollider* Box2dWorld::FindColliderByB2ShapeId(b2ShapeId shapeId) const
	{
		for (uint32_t index = 0; index < _bodies.Size(); ++index)
		{
			Box2dBody*     body = (Box2dBody*)_bodies[index];
			Box2dCollider* collider = body->FindColliderByB2ShapeId(shapeId);
			if (collider != nullptr)
			{
				return collider;
			}
		}
		return nullptr;
	}
}
