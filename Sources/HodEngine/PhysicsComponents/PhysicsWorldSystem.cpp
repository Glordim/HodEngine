#include "HodEngine/PhysicsComponents/Pch.hpp"
#include "HodEngine/PhysicsComponents/Components/Rigidbody2dComponent.hpp"
#include "HodEngine/PhysicsComponents/PhysicsWorldSystem.hpp"
#include "HodEngine/Physics/Physics.hpp"
#include "HodEngine/Physics/World.hpp"

#include <HodEngine/Game/World.hpp>


namespace hod::inline physics
{
	/// @brief
	/// @param world
	PhysicsWorldSystem::PhysicsWorldSystem(game::World& world)
	: game::WorldSystem(world)
	, _physicsWorld(Physics::GetInstance()->CreateWorld())
	{
		EnableChangeLog();
	}

	/// @brief
	PhysicsWorldSystem::~PhysicsWorldSystem()
	{
		DefaultAllocator::GetInstance().Delete(_physicsWorld);
	}

	/// @brief
	/// @return
	const game::WorldSystemType& PhysicsWorldSystem::GetType()
	{
		static const game::WorldSystemType type {"Physics", +[](game::World& world) -> game::WorldSystem* {
			return DefaultAllocator::GetInstance().New<PhysicsWorldSystem>(world);
		}};
		return type;
	}

	/// @brief
	/// @param world
	/// @return
	PhysicsWorldSystem* PhysicsWorldSystem::Get(const game::World& world)
	{
		return static_cast<PhysicsWorldSystem*>(world.FindSystem(GetType()));
	}

	/// @brief
	/// @param world
	/// @return
	World* PhysicsWorldSystem::GetPhysicsWorld(const game::World& world)
	{
		PhysicsWorldSystem* system = Get(world);
		return system != nullptr ? system->_physicsWorld : nullptr;
	}

	/// @brief
	/// @return
	World* PhysicsWorldSystem::GetPhysicsWorld() const
	{
		return _physicsWorld;
	}

	/// @brief
	/// @param fixedDeltaTime
	void PhysicsWorldSystem::OnFixedUpdate(float fixedDeltaTime)
	{
		OnSynchronize();
		_physicsWorld->Update(fixedDeltaTime);
	}

	void PhysicsWorldSystem::OnSynchronize()
	{
		uint64_t tick = GetWorld().AdvanceChangeTick();
		ForEachChange(
			[tick](Component& component, ChangeKind kind)
			{
				if (kind == ChangeKind::Activation && component.GetReflectionDescriptorV().IsCompatible(Rigidbody2dComponent::GetReflectionDescriptor()))
				{
					static_cast<Rigidbody2dComponent&>(component).SynchronizeActivation(tick);
				}
			});
	}
}
