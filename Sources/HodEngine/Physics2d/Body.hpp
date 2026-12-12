#pragma once
#include "HodEngine/Physics2d/Export.hpp"

#include "HodEngine/Core/Vector.hpp"
#include "HodEngine/Math/Vector2.hpp"

#include <cstdint>

namespace hod::inline physics2d
{
	class Shape;
	class World;

	/// @brief A body of a World (World::CreateBody): a handle, copied freely, invalid once it is destroyed (IsValid; its methods
	/// do nothing then). Its shapes are in its own space; positions in the world, angles in degrees
	class HOD_PHYSICS2D_API Body
	{
	public:
		enum class Type : uint8_t
		{
			Static,
			Kinematic,
			Dynamic,
		};

	public:
		Body() = default;

		bool operator==(const Body& other) const = default;

		bool IsValid() const;
		/// @brief Its shapes (the exits of what they touch sent first, see WorldListener), then it
		void Destroy();

		/// @brief What it stands for (its Rigidbody2d...): given back with it in the events
		void  SetUserData(void* userData);
		void* GetUserData() const;

		// Its shapes, in its own space: destroyed with it (Shape::Destroy for one)
		Shape    AddEdgeShape(bool isTrigger, const Vector2& start, const Vector2& end);
		Shape    AddCircleShape(bool isTrigger, const Vector2& position, float radius);
		/// @param height Along its y axis before its rotation, the round ends included
		Shape    AddCapsuleShape(bool isTrigger, const Vector2& position, float height, float radius, float angle);
		Shape    AddBoxShape(bool isTrigger, const Vector2& position, const Vector2& size, float angle);
		/// @brief The convex hull of points (at most 8, the aligned ones dropped): an invalid Shape if they make none
		Shape    AddConvexShape(bool isTrigger, const Vector<Vector2>& points);
		uint32_t GetShapeCount() const;

		/// @brief Created disabled: out of the simulation (no contact, no move) until enabled
		void SetEnabled(bool enabled);

		/// @brief Teleported there, waking what touches it. The same place (within a rounding) isn't a move
		void SetTransform(const Vector2& position, float angle);

		/// @brief For a kinematic body: goes there over the next step of timeStep, through its velocity (what it meets is pushed, not crossed as
		/// with SetTransform). Stops once there
		void MoveTo(const Vector2& position, float angle, float timeStep);

		Vector2 GetPosition() const;
		float   GetRotation() const;

		void    SetVelocity(const Vector2& velocity);
		Vector2 GetVelocity() const;

		/// @param angularVelocity In degrees per second, counterclockwise
		void  SetAngularVelocity(float angularVelocity);
		float GetAngularVelocity() const;

		void AddForce(const Vector2& force);
		void AddImpulse(const Vector2& impulse);

		/// @brief From its shapes' areas and densities (0 for a static or kinematic body)
		float GetMass() const;

		Type GetType() const;
		void SetType(Type type);

		float GetGravityScale() const;
		void  SetGravityScale(float gravityScale);

		/// @brief A fixed rotation body doesn't rotate (the collisions, the torques don't turn it), its transform can still be set
		bool IsFixedRotation() const;
		void SetFixedRotation(bool fixedRotation);

		/// @brief Its position locked on these axes (world space): it only moves along the other one, the rotation stays free (see
		/// SetFixedRotation). Its transform can still be set, the lock follows it
		void SetFreezePosition(bool x, bool y);

		/// @brief For a fast dynamic body: its motion is swept against the dynamic and kinematic bodies too, not only the static ones, so it
		/// doesn't go through them (more expensive)
		void SetContinuousCollision(bool continuousCollision);

	private:
		friend class World;
		friend class Shape;
		friend class MouseJoint;

		explicit Body(uint64_t id);

		/// @brief It and the bodies touching it (moved, they must react)
		void WakeUpWithContacts();

	private:
		uint64_t _id = 0; // Its Box2D id (Physics2d' internals only)
	};
}
