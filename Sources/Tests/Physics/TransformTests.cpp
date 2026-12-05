#include "PhysicsWorldTest.hpp"

#include <HodEngine/Math/Math.hpp>

#include <cmath>

namespace hod
{
	class PhysicsTransformTest : public PhysicsWorldTest
	{
	protected:
		static Vector2 GetBodyPosition(Rigidbody2dComponent* rigidbody)
		{
			return rigidbody->GetInternalBody()->GetPosition();
		}

		static Node2dComponent* GetNode(Rigidbody2dComponent* rigidbody)
		{
			return rigidbody->GetComponent<Node2dComponent>();
		}

		/// @brief The end of a frame (World::Update's synchronization), without a step
		void EndOfFrame()
		{
			PhysicsWorldSystem::Get(*_world)->OnSynchronize();
		}
	};

	// In play, a static body is teleported to its node moved
	TEST_F(PhysicsTransformTest, StaticFollowsItsNode)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		Step();
		GetNode(rigidbody)->SetPosition(Vector2(2.0f, 0.0f));
		Step();
		EXPECT_NEAR(GetBodyPosition(rigidbody).GetX(), 2.0f, 0.001f);
	}

	// Over the step through its velocity (what it meets is pushed), then stopped once its node doesn't move anymore
	TEST_F(PhysicsTransformTest, KinematicGoesThroughItsVelocityThenStops)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Kinematic);
		Step();
		GetNode(rigidbody)->SetPosition(Vector2(1.0f, 0.0f));
		Step();
		EXPECT_NEAR(GetBodyPosition(rigidbody).GetX(), 1.0f, 0.001f);
		EXPECT_NEAR(rigidbody->GetInternalBody()->GetVelocity().GetX(), 60.0f, 0.01f);

		Step();
		EXPECT_EQ(rigidbody->GetInternalBody()->GetVelocity().GetX(), 0.0f);
		EXPECT_NEAR(GetBodyPosition(rigidbody).GetX(), 1.0f, 0.001f);
	}

	// Moved by an update (not a fixed step): its velocity given at the end of the frame, moved by the next step
	TEST_F(PhysicsTransformTest, KinematicMovedByAnUpdate)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Kinematic);
		Step();
		GetNode(rigidbody)->SetPosition(Vector2(1.0f, 0.0f));
		EndOfFrame();
		EXPECT_EQ(GetBodyPosition(rigidbody).GetX(), 0.0f); // Not teleported
		Step();
		EXPECT_NEAR(GetBodyPosition(rigidbody).GetX(), 1.0f, 0.001f);
	}

	// In play, moved by the simulation only: a change of its node is ignored, its node follows its body
	TEST_F(PhysicsTransformTest, DynamicNotPushedByItsNode)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		Step();
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		GetNode(rigidbody)->SetPosition(Vector2(5.0f, 0.0f));
		Step();
		EXPECT_NEAR(GetBodyPosition(rigidbody).GetX(), 0.1f, 0.001f);
		EXPECT_NEAR(GetX(rigidbody), 0.1f, 0.001f); // Written back
		EXPECT_NEAR(rigidbody->GetVelocity().GetX(), 6.0f, 0.001f);
	}

	// Put elsewhere by an order, its velocity kept
	TEST_F(PhysicsTransformTest, DynamicTeleported)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		Step();
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		GetNode(rigidbody)->SetPosition(Vector2(5.0f, 0.0f));
		rigidbody->TeleportToNode();
		Step();
		EXPECT_NEAR(GetBodyPosition(rigidbody).GetX(), 5.1f, 0.001f);
		EXPECT_NEAR(GetX(rigidbody), 5.1f, 0.001f);
	}

	// The simulation not running, the nodes are the authority: every body follows them, each frame
	TEST_F(PhysicsTransformTest, EditorTeleportsEveryBody)
	{
		Rigidbody2dComponent* dynamic = NewBody();
		Rigidbody2dComponent* kinematic = NewBody(Rigidbody2dComponent::Mode::Kinematic);
		_world->Update();
		GetNode(dynamic)->SetPosition(Vector2(3.0f, 0.0f));
		GetNode(kinematic)->SetPosition(Vector2(4.0f, 0.0f));
		_world->Update();
		EXPECT_NEAR(GetBodyPosition(dynamic).GetX(), 3.0f, 0.001f);
		EXPECT_NEAR(GetBodyPosition(kinematic).GetX(), 4.0f, 0.001f);
		EXPECT_EQ(kinematic->GetInternalBody()->GetVelocity().GetX(), 0.0f); // Teleported, not moving
	}

	TEST_F(PhysicsTransformTest, PausedTeleports)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		Step();
		_world->SetEditorPaused(true);
		GetNode(rigidbody)->SetPosition(Vector2(3.0f, 0.0f));
		_world->Update();
		EXPECT_NEAR(GetBodyPosition(rigidbody).GetX(), 3.0f, 0.001f);
	}

	// Written back in its parent's space: its node's position is local
	TEST_F(PhysicsTransformTest, WrittenBackInItsParentsSpace)
	{
		_world->SetEditorPlaying(true);
		Entity* parent = _scene->CreateEntity("Parent");
		Node2dComponent* parentNode = parent->AddComponent<Node2dComponent>();
		parentNode->SetPosition(Vector2(10.0f, 0.0f));
		parentNode->SetRotation(90.0f);
		Rigidbody2dComponent* rigidbody = NewBody();
		rigidbody->GetOwner()->SetParent(parent);
		Step();
		EXPECT_NEAR(GetBodyPosition(rigidbody).GetX(), 10.0f, 0.001f);

		rigidbody->SetVelocity(Vector2(6.0f, 0.0f)); // World +x: the parent's -y
		Step();
		EXPECT_NEAR(GetBodyPosition(rigidbody).GetX(), 10.1f, 0.001f);
		EXPECT_NEAR(GetNode(rigidbody)->GetPosition().GetX(), 0.0f, 0.001f);
		EXPECT_NEAR(GetNode(rigidbody)->GetPosition().GetY(), -0.1f, 0.001f);
		EXPECT_NEAR(std::remainder(GetNode(rigidbody)->GetRotation(), 360.0f), 0.0f, 0.05f);
		EXPECT_NEAR(GetNode(rigidbody)->GetWorldMatrix().GetTranslation().GetX(), 10.1f, 0.001f);
	}

	// A kinematic body under a dynamic one follows it
	TEST_F(PhysicsTransformTest, KinematicChildOfADynamicBody)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* parent = NewBody();
		Rigidbody2dComponent* child = NewBody(Rigidbody2dComponent::Mode::Kinematic);
		child->GetOwner()->SetParent(parent->GetOwner());
		GetNode(child)->SetPosition(Vector2(0.0f, 3.0f));
		Step();
		parent->SetVelocity(Vector2(6.0f, 0.0f));
		Step(); // The parent moves, its node written back
		Step(); // The child goes where its node is now
		EXPECT_NEAR(GetBodyPosition(child).GetX(), GetBodyPosition(parent).GetX() - 0.1f, 0.001f);
		EXPECT_NEAR(GetBodyPosition(child).GetY(), 3.0f, 0.001f);
	}
}
