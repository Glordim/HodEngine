#pragma once
#include "HodEngine/PhysicsComponents/Export.hpp"

#include <HodEngine/Game/WorldSystem.hpp>

#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/Core/Weakable/WeakPtr.hpp>
#include <HodEngine/Math/Matrix4.hpp>

#include <unordered_map>

namespace hod::inline game
{
	class Entity;
	class NodeComponent;
}

namespace hod::inline physics
{
	class Body;
	class Collider2dComponent;
	class Rigidbody2dComponent;
	class World;

	/// @brief The physics simulation of a game::World: steps its physics World each fixed step, after the scenes' FixedUpdate. Reflects the
	/// rigidbodies and the colliders into it, those changed only (its world's log, World::RecordChange), before each step and at the end of
	/// each frame, played or not: the bodies' being in effect and their nodes (see Rigidbody2dComponent), the colliders' shapes on them (see
	/// Collider2dComponent). Owns the implicit static bodies: one per entity having colliders without a Rigidbody2d (on it or above), made
	/// with its first one, deleted with its last one, teleported to its node when it changes
	class HOD_PHYSICS_COMPONENTS_API PhysicsWorldSystem : public game::WorldSystem
	{
	public:
		explicit PhysicsWorldSystem(game::World& world);
		~PhysicsWorldSystem() override;

	public:
		static const game::WorldSystemType& GetType();

		/// @return nullptr if the world has no physics (the Physics module isn't registered)
		static PhysicsWorldSystem* Get(const game::World& world);

		/// @return nullptr if the world has no physics (the Physics module isn't registered)
		static World* GetPhysicsWorld(const game::World& world);

		World* GetPhysicsWorld() const;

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
		Body& AcquireImplicitBody(const Entity& entity, NodeComponent& node);
		/// @return nullptr if it has none
		Body* FindImplicitBody(const Entity& entity) const;
		/// @brief One collider less on it: deleted with the last one
		void  ReleaseImplicitBody(const Entity& entity);
		/// @brief Where an implicit body is put on its entity's node: its world matrix without its scale (a body has none)
		static Matrix4 GetImplicitBodyMatrix(NodeComponent& node);
		static void    PlaceImplicitBody(Body& body, NodeComponent& node);

	private:
		World* _physicsWorld = nullptr;

		/// @brief Kinematic bodies moving over the step to come since its last synchronization: stopped at the next one if their nodes
		/// didn't move again
		Vector<WeakPtr<Rigidbody2dComponent>> _movingKinematics;

		struct ImplicitBody
		{
			Body*    _body = nullptr;
			uint32_t _colliderCount = 0;
		};

		/// @brief By entity: released by its colliders before it is deleted
		std::unordered_map<const Entity*, ImplicitBody> _implicitBodies;
	};
}
