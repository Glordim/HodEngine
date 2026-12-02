#pragma once
#include "HodEngine/PhysicsComponents/Export.hpp"

#include <HodEngine/Game/WorldSystem.hpp>

namespace hod::inline physics
{
	class Rigidbody2dComponent;
	class World;

	/// @brief The physics simulation of a game::World: steps its physics World each fixed step, after the scenes' FixedUpdate. Reflects the
	/// rigidbodies being in effect or not into it, before each step and each frame: those changed only (its world's log, World::RecordChange)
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
		World* _physicsWorld = nullptr;
	};
}
