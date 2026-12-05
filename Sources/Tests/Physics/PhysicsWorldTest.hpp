#pragma once
#include <gtest/gtest.h>

#include <HodEngine/Physics/Body.hpp>
#include <HodEngine/Physics/Physics.hpp>
#include <HodEngine/PhysicsComponents/Components/BoxCollider2dComponent.hpp>
#include <HodEngine/PhysicsComponents/Components/Rigidbody2dComponent.hpp>
#include <HodEngine/PhysicsComponents/PhysicsWorldSystem.hpp>

#include <HodEngine/Game/Components/Node2dComponent.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/World.hpp>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>

namespace hod
{
	/// @brief A world with its physics, stepped by hand
	class PhysicsWorldTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			FrameSequencer::CreateInstance(); // For World::Init
			ASSERT_TRUE(Physics::CreatePhysicsInstance()->Init());
			ASSERT_TRUE(WorldSystemRegistry::Register(PhysicsWorldSystem::GetType()));
			_world = DefaultAllocator::GetInstance().New<game::World>();
			_world->Init();
			_scene = DefaultAllocator::GetInstance().New<Scene>();
			_world->AddScene(_scene); // Deletes it
		}

		void TearDown() override
		{
			DefaultAllocator::GetInstance().Delete(_world);
			WorldSystemRegistry::Unregister(PhysicsWorldSystem::GetType());
			Physics::DestroyPhysicsInstance();
			FrameSequencer::DestroyInstance();
		}

		/// @brief Without gravity, a box: it moves only as told
		Rigidbody2dComponent* NewBody(Rigidbody2dComponent::Mode mode = Rigidbody2dComponent::Mode::Dynamic)
		{
			Rigidbody2dComponent* rigidbody = _scene->CreateEntity("Body")->AddComponent<Rigidbody2dComponent>();
			rigidbody->SetMode(mode);
			rigidbody->SetGravityScale(0.0f);
			rigidbody->GetOwner()->AddComponent<BoxCollider2dComponent>();
			return rigidbody;
		}

		/// @brief As World::UpdatePlaying does for a fixed step
		void Step()
		{
			_scene->FixedUpdate();
			PhysicsWorldSystem::Get(*_world)->OnFixedUpdate(1.0f / 60.0f);
		}

		/// @brief An order straight to the body, nothing synchronized: a disabled one ignores it
		static bool IsBodyEnabled(Rigidbody2dComponent* rigidbody)
		{
			Body*   body = rigidbody->GetInternalBody();
			Vector2 velocity = body->GetVelocity();
			body->SetVelocity(Vector2(3.0f, 0.0f));
			bool enabled = body->GetVelocity().GetX() == 3.0f;
			body->SetVelocity(velocity);
			return enabled;
		}

		/// @brief Its node's local position
		static float GetX(Rigidbody2dComponent* rigidbody)
		{
			return rigidbody->GetComponent<Node2dComponent>()->GetPosition().GetX();
		}

		game::World* _world = nullptr;
		Scene*       _scene = nullptr;
	};
}
