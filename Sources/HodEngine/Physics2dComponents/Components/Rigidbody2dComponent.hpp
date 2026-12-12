#pragma once
#include "HodEngine/Physics2dComponents/Export.hpp"

#include "HodEngine/Core/Event.hpp"
#include "HodEngine/Math/Matrix4.hpp"
#include "HodEngine/Math/Vector2.hpp"
#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/RequiredComponent.hpp"
#include "HodEngine/Physics2dComponents/Components/CollisionEvent.hpp"
#include <HodEngine/Physics2d/Body.hpp>

#include "HodEngine/Core/Vector.hpp"

namespace hod::inline game
{
	class Node2dComponent;
}

namespace hod::inline physics2d
{
	class Collider2dComponent;

	/// @brief
	class HOD_PHYSICS2D_COMPONENTS_API Rigidbody2dComponent : public Component
	{
		REFLECTED_CLASS(Rigidbody2dComponent, Component)

	public:
		enum class Mode : uint8_t
		{
			Static = 0,
			Kinematic,
			Dynamic,

			Count
		};
		REFLECTED_ENUM(HOD_PHYSICS2D_COMPONENTS_API, Mode);

	public:
		Rigidbody2dComponent() = default;
		Rigidbody2dComponent(const Rigidbody2dComponent&) = delete;
		Rigidbody2dComponent(Rigidbody2dComponent&&) = delete;
		~Rigidbody2dComponent() override;

		void operator=(const Rigidbody2dComponent&) = delete;
		void operator=(Rigidbody2dComponent&&) = delete;

	public:
		void OnConstruct() override;
		void OnAwake() override;
		void OnStart() override;
		void OnDestruct() override;

		// Its body follows its node, synchronized by the Physics2dWorldSystem from its world's log, before each step and at the end of each
		// frame:
		// - the simulation not running (the editor, a pause): every body is teleported to its node changed;
		// - in play, a static body is teleported to its node changed, a kinematic one goes there over the step through its velocity (what
		//   it meets is pushed, not crossed, see Body::MoveTo) and stops at the next synchronization if its node didn't move again, a dynamic one is
		//   moved by the simulation, its node following it (in its parent's space), and teleported to its node changed by anything else
		//   (itself, an ancestor), its velocity kept: not to do each frame, it goes through what is on the way (SetVelocity, AddForce to
		//   move it). An ancestor moved by the simulation doesn't move it: it has its own.

		/// @brief Teleports its body where its node is, at once (not at the next synchronization), its velocity kept for a dynamic one: in
		/// play, to put a kinematic one without pushing what is on the way (a respawn, a portal)
		void TeleportToNode();

		/// @return Its body, invalid while it isn't constructed
		Body GetInternalBody() const;

		void SetMode(Mode mode);
		Mode GetMode() const;
		bool IsDynamic() const;

		void  SetGravityScale(float gravityScale);
		float GetGravityScale() const;

		/// @brief Its rotation locked: the collisions, the torques don't turn it (see Body::SetFixedRotation)
		void SetFixedRotation(bool fixedRotation);
		bool GetFixedRotation() const;

		/// @brief For a fast dynamic body: it doesn't go through the other dynamic and kinematic bodies (see Body::SetContinuousCollision)
		void SetContinuousCollision(bool continuousCollision);
		bool GetContinuousCollision() const;

		/// @brief Its position locked on these world axes: it only moves along the other one (see Body::SetFreezePosition)
		void SetFreezePositionX(bool freeze);
		bool GetFreezePositionX() const;
		void SetFreezePositionY(bool freeze);
		bool GetFreezePositionY() const;

		// The orders to its body (and what is read from it): effective at once, its pending activation synchronized first
		void    SetVelocity(const Vector2& velocity);
		Vector2 GetVelocity();

		void AddForce(const Vector2& force);
		void AddImpulse(const Vector2& impulse);

		// Those of all its colliders (each emits its own too, Collider2dComponent): one place for a group's events
		Event<const CollisionEvent&>& GetOnCollisionEnterEvent();
		Event<const CollisionEvent&>& GetOnCollisionExitEvent();

		Event<const TriggerEvent&>& GetOnTriggerEnterEvent();
		Event<const TriggerEvent&>& GetOnTriggerExitEvent();

	private:
		friend class Physics2dWorldSystem;
		friend class Collider2dComponent;

		void GetNodeTransform(Vector2& position, float& rotation) const;
		/// @brief Where its body is put on its node: its node's world matrix without its scale (a body has none)
		Matrix4 GetBodyMatrix() const;

		/// @brief Its body in the physics while it is in effect, placed on its node when it comes back. Called by the Physics2dWorldSystem
		/// @param tick From World::AdvanceChangeTick
		void SynchronizeActivation(uint64_t tick);
		/// @brief Its own now, without waiting for the Physics2dWorldSystem: before an order to its body, ignored by a disabled one
		void SynchronizePendingActivation();
		/// @brief Its body where its node is (TeleportToNode without its activation synchronized first: called by the synchronizations)
		void PlaceOnNode();
		/// @brief Its node changed (see above). Called by the Physics2dWorldSystem
		/// @param simulating In play and not paused
		/// @param timeStep Of the step to come, for a kinematic body
		/// @return It is a kinematic body moving over this step
		bool SynchronizeTransform(bool simulating, float timeStep);
		/// @brief A kinematic body moved by the previous step and not since: there already, its velocity back to 0
		void StopKinematic(float timeStep);
		/// @brief Its node, in its node's parent's space, where its dynamic body is: moved by the simulation, or its node by an ancestor's
		/// written back. Nothing for the other modes
		void WriteBackToNode();

		/// @brief One of its colliders' events (after the collider's own). Called by the Physics2dWorldSystem
		void EmitCollision(const CollisionEvent& event, bool enter);
		void EmitTrigger(const TriggerEvent& event, bool enter);

	private:
		Body     _body;
		/// @brief Its own last synchronization (World::AdvanceChangeTick): an order synchronizes its body alone
		uint64_t _activationSyncTick = 0;
		/// @brief Its node's transform its body was last put on, or written back: a dynamic body is teleported to another one only
		Vector2  _syncedPosition = Vector2::Zero;
		float    _syncedRotation = 0.0f;
		bool     _movedThisStep = false;    // A kinematic body moving over the step to come
		/// @brief Those whose shapes are on its body (Collider2dComponent::SynchronizeShapes): told when it is deleted
		Vector<WeakPtr<Collider2dComponent>> _colliders;

		Mode  _mode = Mode::Static;
		float _gravityScale = 1.0f;
		bool  _fixedRotation = false;
		bool  _continuousCollision = false;
		bool  _freezePositionX = false;
		bool  _freezePositionY = false;

		Event<const CollisionEvent&> _onCollisionEnterEvent;
		Event<const CollisionEvent&> _onCollisionExitEvent;

		Event<const TriggerEvent&> _onTriggerEnterEvent;
		Event<const TriggerEvent&> _onTriggerExitEvent;

		RequiredComponent<Node2dComponent> _node2d;
	};
}
