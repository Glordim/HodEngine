#pragma once
#include "HodEngine/Physics/Export.hpp"
#include "HodEngine/Physics/Collision.hpp"

#include "HodEngine/Core/Vector.hpp"
#include <functional>
#include "HodEngine/Math/Vector2.hpp"

namespace hod::inline physics
{
	class Collider;

	/// @brief 
	class HOD_PHYSICS_API Body
	{
	public:

		enum Type
		{
			Static,
			Kinematic,
			Dynamic,
		};

	public:
							Body() = default;
		virtual				~Body();

	public:

		void				SetUserData(void* userData);
		void*				GetUserData() const;

		void				SetMoveEventCallback(std::function<void(const Vector2& position, float rotation)> callback);
		const std::function<void(const Vector2& position, float rotation)>& GetMoveEventCallback() const;

		void				SetCollisionEnterCallback(std::function<void(const Collision& collision)> callback);
		const std::function<void(const Collision& collision)>& GetCollisionEnterCallback() const;

		void				SetCollisionExitCallback(std::function<void(const Collision& collision)> callback);
		const std::function<void(const Collision& collision)>& GetCollisionExitCallback() const;

		void				SetTriggerEnterCallback(std::function<void(const Collider& trigger, const Collider& visitor)> callback);
		const std::function<void(const Collider& trigger, const Collider& visitor)>& GetTriggerEnterCallback() const;

		void				SetTriggerExitCallback(std::function<void(const Collider& trigger, const Collider& visitor)> callback);
		const std::function<void(const Collider& trigger, const Collider& visitor)>& GetTriggerExitCallback() const;

		// Its shapes, in its own space (positions relative to it, angles in degrees): owned by it, deleted with it
		virtual void		ClearAllShapes() = 0;
		/// @brief Deletes this shape of its
		void				RemoveShape(Collider* collider);
		const Vector<Collider*>& GetShapes() const;
		virtual Collider*	AddEdgeShape(bool isTrigger, const Vector2& startPosition, const Vector2& endPosition) = 0;
		virtual Collider*	AddCircleShape(bool isTrigger, const Vector2& position, float radius) = 0;
		/// @param height Along its y axis before its rotation, the round ends included
		virtual Collider*	AddCapsuleShape(bool isTrigger, const Vector2& position, float height, float radius, float angle) = 0;
		virtual Collider*	AddBoxShape(bool isTrigger, const Vector2& position, const Vector2& size, float angle) = 0;
		virtual Collider*	AddConvexShape(bool isTrigger, const Vector<Vector2>& vertices) = 0;

		virtual void		SetEnabled(bool enabled) = 0;
		/// @param angle In degrees
		virtual void		SetTransform(const Vector2& position, float angle, const Vector2& scale) = 0;

		/// @brief For a kinematic body: goes there over the next step of timeStep, through its velocity (what it meets is pushed, not crossed as
		/// with SetTransform). Stops once there
		/// @param angle In degrees
		virtual void		MoveTo(const Vector2& position, float angle, float timeStep) = 0;

		virtual Vector2		GetPosition() const = 0;
		/// @return In degrees
		virtual float		GetRotation() const = 0;

		virtual void		SetVelocity(const Vector2& velocity) = 0;
		virtual Vector2		GetVelocity() const = 0;

		virtual void		AddForce(const Vector2& force) = 0;
		virtual void		AddImpulse(const Vector2& impulse) = 0;

		virtual void		GetCollisions(Vector<Collision>& collisions) = 0;

		virtual Type		GetType() const = 0;
		virtual void		SetType(Type type) = 0;

		virtual float		GetGravityScale() const = 0;
		virtual void		SetGravityScale(float gravityScale) = 0;

		/// @brief A fixed rotation body doesn't rotate (the collisions, the torques don't turn it), its transform can still be set
		virtual bool		IsFixedRotation() const = 0;
		virtual void		SetFixedRotation(bool fixedRotation) = 0;

		/// @brief Its position locked on these axes (world space): it only moves along the other one, the rotation stays free (see
		/// SetFixedRotation). Its transform can still be set, the lock follows it
		virtual void		SetFreezePosition(bool x, bool y) = 0;

		/// @brief For a fast dynamic body: its motion is swept against the dynamic and kinematic bodies too, not only the static ones, so it
		/// doesn't go through them (more expensive)
		virtual void		SetContinuousCollision(bool continuousCollision) = 0;

	protected:

		Vector<Collider*> _colliders;

		std::function<void(const Vector2& position, float rotation)> _moveCallback;
		std::function<void(const Collision& collision)> _collisionEnterCallback;
		std::function<void(const Collision& collision)> _collisionExitCallback;
		std::function<void(const Collider& trigger, const Collider& visitor)> _triggerEnterCallback;
		std::function<void(const Collider& trigger, const Collider& visitor)> _triggerExitCallback;

		void* _userData = nullptr;
	};
}
