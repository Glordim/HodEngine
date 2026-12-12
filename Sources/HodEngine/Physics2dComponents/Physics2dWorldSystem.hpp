#pragma once
#include "HodEngine/Physics2dComponents/Export.hpp"

#include <HodEngine/Game/WorldSystem.hpp>

#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/Core/Weakable/WeakPtr.hpp>
#include <HodEngine/Math/Matrix4.hpp>
#include <HodEngine/Physics2d/World.hpp>

#include <unordered_map>

namespace hod::inline game
{
	class Entity;
	class NodeComponent;
}

namespace hod::inline physics2d
{
	class Collider2dComponent;
	class Rigidbody2dComponent;

	/// @brief The physics simulation of a game::World: steps its physics2d::World each fixed step, after the scenes' FixedUpdate. Reflects the
	/// rigidbodies and the colliders into it, those changed only (its world's log, World::RecordChange), before each step and at the end of
	/// each frame, played or not: the bodies' being in effect and their nodes (see Rigidbody2dComponent), the colliders' shapes on them (see
	/// Collider2dComponent). Owns the implicit static bodies: one per entity having colliders without a Rigidbody2d (on it or above), made
	/// with its first one, deleted with its last one, teleported to its node when it changes. Its physics2d::World's listener: gives the
	/// events to the colliders then to their Rigidbody2d (the shapes' and the bodies' user data), the moves of the dynamic bodies to their
	/// nodes
	class HOD_PHYSICS2D_COMPONENTS_API Physics2dWorldSystem : public game::WorldSystem, private physics2d::WorldListener
	{
	public:
		explicit Physics2dWorldSystem(game::World& world);
		~Physics2dWorldSystem() override;

	public:
		static const game::WorldSystemType& GetType();

		/// @return nullptr if the world has no physics (the Physics2d module isn't registered)
		static Physics2dWorldSystem* Get(const game::World& world);

		/// @return nullptr if the world has no physics (the Physics2d module isn't registered)
		static physics2d::World* GetPhysicsWorld(const game::World& world);

		physics2d::World& GetPhysicsWorld();

		void OnFixedUpdate(float fixedDeltaTime) override;
		void OnSynchronize() override;

	private:
		/// @brief Before each step, at the end of each frame: what changed since its last time
		void Synchronize(float timeStep);
		bool IsSimulating() const;
		/// @brief Its shapes synchronized after reading the log, once
		static void MarkCollider(Collider2dComponent& collider, Vector<WeakPtr<Collider2dComponent>>& colliders);
		/// @brief Those of an entity and of those below it: a Rigidbody2d constructed or back in effect there, the closest one of some
		static void MarkCollidersBelow(Entity& entity, Vector<WeakPtr<Collider2dComponent>>& colliders);

		friend class Collider2dComponent;

		/// @brief The implicit body of an entity, made and placed on its node if it has none: one more collider on it
		Body AcquireImplicitBody(const Entity& entity, NodeComponent& node);
		/// @return Invalid if it has none
		Body FindImplicitBody(const Entity& entity) const;
		/// @brief One collider less on it: deleted with the last one
		void  ReleaseImplicitBody(const Entity& entity);
		/// @brief Where an implicit body is put on its entity's node: its world matrix without its scale (a body has none)
		static Matrix4 GetImplicitBodyMatrix(NodeComponent& node);
		static void    PlaceImplicitBody(Body body, NodeComponent& node);

		/// @brief The dynamic bodies under an entity moved by the simulation: their nodes put back where their bodies are, not dragged by it
		static void WriteBackBelow(Entity& entity);

		// physics2d::WorldListener
		void OnBodyMoved(Body body, const Vector2& position, float rotation) override;
		void OnContactBegin(const Contact& contact) override;
		void OnContactEnd(const Contact& contact) override;
		void OnTriggerBegin(const TriggerOverlap& overlap) override;
		void OnTriggerEnd(const TriggerOverlap& overlap) override;

		/// @brief To each side (its collider then its Rigidbody2d), each its own view of it
		static void DispatchContact(const Contact& contact, bool enter);
		static void DispatchCollision(Shape shape, Shape other, const Vector2& normal, bool enter);
		static void DispatchTrigger(Shape shape, Shape other, bool enter);

	private:
		physics2d::World _physicsWorld;

		/// @brief Kinematic bodies moving over the step to come since its last synchronization: stopped at the next one if their nodes
		/// didn't move again
		Vector<WeakPtr<Rigidbody2dComponent>> _movingKinematics;

		struct ImplicitBody
		{
			Body     _body;
			uint32_t _colliderCount = 0;
		};

		/// @brief By entity: released by its colliders before it is deleted
		std::unordered_map<const Entity*, ImplicitBody> _implicitBodies;
	};
}
