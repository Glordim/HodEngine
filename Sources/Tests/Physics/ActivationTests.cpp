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
	class PhysicsActivationTest : public ::testing::Test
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

		static float GetX(Rigidbody2dComponent* rigidbody)
		{
			return rigidbody->GetComponent<Node2dComponent>()->GetPosition().GetX();
		}

		game::World* _world = nullptr;
		Scene*       _scene = nullptr;
	};

	// The editor's edits too: by the world's frame, not playing
	TEST_F(PhysicsActivationTest, ReflectedNotPlaying)
	{
		Rigidbody2dComponent* rigidbody = NewBody();
		EXPECT_FALSE(IsBodyEnabled(rigidbody));
		_world->Update();
		EXPECT_TRUE(IsBodyEnabled(rigidbody));

		rigidbody->SetEnabled(false);
		EXPECT_TRUE(IsBodyEnabled(rigidbody)); // Not at once
		_world->Update();
		EXPECT_FALSE(IsBodyEnabled(rigidbody));

		rigidbody->SetEnabled(true);
		rigidbody->GetOwner()->SetActive(false);
		_world->Update();
		EXPECT_FALSE(IsBodyEnabled(rigidbody));
	}

	// Never a step late: synchronized before each one, not only each frame
	TEST_F(PhysicsActivationTest, ReflectedBeforeEachStep)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		Step();
		EXPECT_TRUE(IsBodyEnabled(rigidbody));
		rigidbody->SetEnabled(false);
		Step();
		EXPECT_FALSE(IsBodyEnabled(rigidbody));
	}

	// An order right after the activation isn't lost, nor by the synchronization coming after it
	TEST_F(PhysicsActivationTest, SetVelocityOnceActivated)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		Step();
		EXPECT_NEAR(GetX(rigidbody), 0.1f, 0.01f);
	}

	TEST_F(PhysicsActivationTest, AddImpulseOnceActivated)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		Step();
		rigidbody->SetEnabled(false);
		Step();
		rigidbody->SetEnabled(true);
		rigidbody->AddImpulse(Vector2(10.0f, 0.0f));
		Step();
		EXPECT_GT(GetX(rigidbody), 0.0f);
	}

	TEST_F(PhysicsActivationTest, AddForceOnceActivated)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		rigidbody->AddForce(Vector2(1000.0f, 0.0f));
		Step();
		EXPECT_GT(GetX(rigidbody), 0.0f);
	}

	// Its body synchronized by the order, the activation changed again after it: for the next synchronization
	TEST_F(PhysicsActivationTest, DeactivatedAfterAnOrder)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		rigidbody->SetEnabled(false);
		Step();
		EXPECT_FALSE(IsBodyEnabled(rigidbody));
		EXPECT_EQ(GetX(rigidbody), 0.0f);
	}

	// What is read is up to date
	TEST_F(PhysicsActivationTest, GetVelocityOnceDeactivated)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		Step();
		EXPECT_NEAR(rigidbody->GetVelocity().GetX(), 6.0f, 0.01f);
		rigidbody->SetEnabled(false);
		EXPECT_EQ(rigidbody->GetVelocity().GetX(), 0.0f);
	}

	// A kinematic body follows its node from its first step
	TEST_F(PhysicsActivationTest, KinematicMovedOnceActivated)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Kinematic);
		rigidbody->GetComponent<Node2dComponent>()->SetPosition(Vector2(2.0f, 0.0f));
		Step();
		EXPECT_TRUE(IsBodyEnabled(rigidbody));
		EXPECT_NEAR(rigidbody->GetInternalBody()->GetPosition().GetX(), 2.0f, 0.01f);
	}

	// Pooled: released then taken again in the same frame, it starts over where its node is now
	TEST_F(PhysicsActivationTest, StoppedThenStartedInBetween)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		Step();
		rigidbody->GetOwner()->SetActive(false);
		rigidbody->GetComponent<Node2dComponent>()->SetPosition(Vector2(5.0f, 0.0f));
		rigidbody->GetOwner()->SetActive(true);
		Step();
		EXPECT_NEAR(GetX(rigidbody), 5.0f, 0.01f);
		EXPECT_EQ(rigidbody->GetVelocity().GetX(), 0.0f);
	}

	// From a collision's event, while the physics' events are gone through: the body is left alone until the next step
	TEST_F(PhysicsActivationTest, DeactivatedFromAnEvent)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* wall = NewBody(Rigidbody2dComponent::Mode::Static);
		wall->GetComponent<Node2dComponent>()->SetPosition(Vector2(1.1f, 0.0f));
		Rigidbody2dComponent* rigidbody = NewBody();
		int                   collisionCount = 0;
		bool                  enabledInEvent = false;
		auto slot = rigidbody->GetOnCollisionEnterEvent().Connect(
		    [&](const CollisionEvent&)
		    {
			    ++collisionCount;
			    rigidbody->SetEnabled(false);
			    enabledInEvent = IsBodyEnabled(rigidbody);
		    });
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		for (int step = 0; step < 20 && collisionCount == 0; ++step)
		{
			Step();
		}
		EXPECT_EQ(collisionCount, 1);
		EXPECT_TRUE(enabledInEvent);
		Step();
		EXPECT_FALSE(IsBodyEnabled(rigidbody));
	}

	// Its scene removed then added to another world (its ticks elsewhere): its body there in effect
	TEST_F(PhysicsActivationTest, MovedToAnotherWorld)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		for (int step = 0; step < 10; ++step)
		{
			Step();
		}
		ASSERT_TRUE(_world->RemoveScene(_scene));

		game::World* other = DefaultAllocator::GetInstance().New<game::World>();
		other->Init();
		other->SetEditorPlaying(true);
		ASSERT_TRUE(other->AddScene(_scene)); // Deletes it
		_scene->FixedUpdate();
		PhysicsWorldSystem::Get(*other)->OnFixedUpdate(1.0f / 60.0f);
		EXPECT_TRUE(IsBodyEnabled(rigidbody));
		DefaultAllocator::GetInstance().Delete(other);
	}

	// Destroyed, pending or not: forgotten by the system
	TEST_F(PhysicsActivationTest, Destroyed)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		rigidbody->SetEnabled(false);
		_world->DestroyEntity(rigidbody->GetOwner());
		Step();
		_world->Update();
	}
}
