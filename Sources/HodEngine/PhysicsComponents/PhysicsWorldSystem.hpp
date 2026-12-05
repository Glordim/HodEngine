#pragma once
#include "HodEngine/PhysicsComponents/Export.hpp"

#include <HodEngine/Game/WorldSystem.hpp>

#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/Core/Weakable/WeakPtr.hpp>

namespace hod::inline game
{
	class Entity;
}

namespace hod::inline physics
{
	class Collider2dComponent;
	class Rigidbody2dComponent;
	class World;

	/// @brief The physics simulation of a game::World: steps its physics World each fixed step, after the scenes' FixedUpdate. Reflects the
	/// rigidbodies and the colliders into it, those changed only (its world's log, World::RecordChange), before each step and at the end of
	/// each frame, played or not: the bodies' being in effect and their nodes (see Rigidbody2dComponent), the colliders' shapes on them (see
	/// Collider2dComponent)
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

	private:
		World* _physicsWorld = nullptr;

		/// @brief Kinematic bodies moving over the step to come since its last synchronization: stopped at the next one if their nodes
		/// didn't move again
		Vector<WeakPtr<Rigidbody2dComponent>> _movingKinematics;
	};
}
