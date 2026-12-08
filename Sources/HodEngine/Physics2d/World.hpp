#pragma once
#include "HodEngine/Physics2d/Export.hpp"

#include "HodEngine/Physics2d/Body.hpp"
#include "HodEngine/Physics2d/DebugDrawer.hpp"
#include "HodEngine/Physics2d/MouseJoint.hpp"
#include "HodEngine/Physics2d/Shape.hpp"

#include "HodEngine/Core/Vector.hpp"
#include "HodEngine/Math/Vector2.hpp"

#include <cstdint>

namespace hod::inline physics2d
{
	/// @brief Two shapes touching (or not anymore)
	struct Contact
	{
		Shape   _shapeA;
		Shape   _shapeB;
		Vector2 _normal; // From A towards B; for an end, the last one if a shape is destroyed, Zero otherwise
	};

	/// @brief A shape in a trigger (or not anymore)
	struct TriggerOverlap
	{
		Shape _trigger;
		Shape _visitor;
	};

	/// @brief What happens in a World: during its Step (after the simulation), or at once when a shape is destroyed (the exits of
	/// what it touched, both sides still there). Its shapes are valid when it is called; a call may destroy some (check IsValid after)
	class HOD_PHYSICS2D_API WorldListener
	{
	public:
		virtual ~WorldListener() = default;

		/// @brief A body moved by the simulation (a dynamic one): its new place in the world
		virtual void OnBodyMoved(Body body, const Vector2& position, float rotation) = 0;

		virtual void OnContactBegin(const Contact& contact) = 0;
		virtual void OnContactEnd(const Contact& contact) = 0;

		virtual void OnTriggerBegin(const TriggerOverlap& overlap) = 0;
		virtual void OnTriggerEnd(const TriggerOverlap& overlap) = 0;
	};

	/// @brief A 2D physics simulation (Box2D underneath, never seen): its bodies, stepped by hand, its events to a listener
	class HOD_PHYSICS2D_API World
	{
	public:
		World();
		World(const World&) = delete;
		World(World&&) = delete;
		/// @brief Its bodies with it, without event
		~World();

		void operator=(const World&) = delete;
		void operator=(World&&) = delete;

	public:
		/// @brief Who gets its events (nullptr: nobody)
		void SetListener(WorldListener* listener);

		/// @brief Created disabled (Body::SetEnabled)
		/// @param rotation In degrees
		Body CreateBody(Body::Type type, const Vector2& position, float rotation);

		/// @brief body's point at anchor pulled towards a target (MouseJoint::SetTarget), anchor at first: a drag through the simulation
		/// @param anchor In the world: where the body is held (usually on it, under the pointer)
		/// @param maxForce The most it pulls with (see MouseJoint::SetMaxForce)
		/// @return Invalid if body is
		MouseJoint CreateMouseJoint(Body body, const Vector2& anchor, float maxForce);

		/// @brief The shapes of its enabled bodies containing point, triggers included (Shape::IsTrigger): what is under a pointer
		/// @param shapes Cleared first
		void QueryPoint(const Vector2& point, Vector<Shape>& shapes) const;

		/// @brief The simulation moved on by timeStep, then its events given to its listener
		void Step(float timeStep);

		DebugDrawer& GetDebugDrawer();

	private:
		friend class Body;
		friend class Shape;
		friend class DebugDrawer;

		/// @brief The contacts and the trigger overlaps of a shape about to be destroyed: their ends to the listener, now
		void EndTouchesOf(Shape shape);

		/// @brief Its triggers: those a shape is in, at its destruction (Box2D only gives a trigger's visitors)
		void AddTrigger(Shape trigger);
		void RemoveTrigger(Shape trigger);

	private:
		uint32_t         _id = 0; // Its Box2D id
		uint64_t         _mouseJointsGround = 0; // The static body without shapes its mouse joints hold on to (Box2D's need one), at the first
		WorldListener* _listener = nullptr;
		Vector<Shape>    _triggers;
		DebugDrawer      _debugDrawer;
	};
}
