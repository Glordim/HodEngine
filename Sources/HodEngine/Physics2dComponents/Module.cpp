#include "HodEngine/Physics2dComponents/Pch.hpp"
#include <HodEngine/Core/Module.hpp>
#include "HodEngine/Physics2dComponents/Physics2dWorldSystem.hpp"

#include "HodEngine/Physics2dComponents/Components/BoxCollider2dComponent.hpp"
#include "HodEngine/Physics2dComponents/Components/CapsuleCollider2dComponent.hpp"
#include "HodEngine/Physics2dComponents/Components/CircleCollider2dComponent.hpp"
#include "HodEngine/Physics2dComponents/Components/Collider2dComponent.hpp"
#include "HodEngine/Physics2dComponents/Components/EdgeCollider2dComponent.hpp"
#include "HodEngine/Physics2dComponents/Components/MultiShapeCollider2dComponent.hpp"
#include "HodEngine/Physics2dComponents/Components/Rigidbody2dComponent.hpp"

#include <HodEngine/Core/Memory/MemoryOperator.hpp>
#include <HodEngine/Game/GameRegistrar.hpp>

REDIRECT_NEW_DELETE_OPERATOR_TO_MEMORY_MANAGER

namespace hod::inline physics2d
{
	/// @brief The components and the world system (the physics engine is Physics2d')
	HOD_STARTUP_MODULE(Physics2dComponents, registration)
	{
		GameRegistrar gameRegistrar(registration);
		gameRegistrar.RegisterComponent<Collider2dComponent>();
		gameRegistrar.RegisterComponent<MultiShapeCollider2dComponent>();
		gameRegistrar.RegisterComponent<BoxCollider2dComponent>();
		gameRegistrar.RegisterComponent<CircleCollider2dComponent>();
		gameRegistrar.RegisterComponent<CapsuleCollider2dComponent>();
		gameRegistrar.RegisterComponent<EdgeCollider2dComponent>();
		gameRegistrar.RegisterComponent<Rigidbody2dComponent>();

		gameRegistrar.RegisterWorldSystem(Physics2dWorldSystem::GetType());
		return true;
	}
}
