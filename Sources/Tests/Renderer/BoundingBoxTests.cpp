#include <gtest/gtest.h>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Game/Components/Node2dComponent.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/World.hpp>
#include <HodEngine/RendererComponents/Components/TextureRendererComponent.hpp>

namespace hod
{
	// Without a texture: a unit square, centered on its node, then placed, scaled and turned by its node and its parent's
	TEST(BoundingBox, InTheWorldPlacedByItsNode)
	{
		World  world;
		Scene* scene = DefaultAllocator::GetInstance().New<Scene>();
		world.AddScene(scene);

		Entity* parent = scene->CreateEntity("Parent");
		parent->AddComponent<Node2dComponent>()->SetPosition(Vector2(10.0f, 0.0f));
		Entity* entity = scene->CreateEntity("Entity");
		entity->SetParent(parent);
		TextureRendererComponent* renderer = entity->AddComponent<TextureRendererComponent>();
		Node2dComponent*          node = entity->GetComponent<Node2dComponent>();

		Rect local = renderer->GetBoundingBox();
		EXPECT_EQ(local.GetMin(), Vector2(-0.5f, -0.5f));
		EXPECT_EQ(local.GetMax(), Vector2(0.5f, 0.5f));

		node->SetPosition(Vector2(1.0f, 2.0f));
		node->SetScale(Vector2(4.0f, 2.0f));
		EXPECT_EQ(renderer->GetBoundingBox(), local);
		Rect inWorld = renderer->GetWorldBoundingBox();
		EXPECT_EQ(inWorld.GetMin(), Vector2(9.0f, 1.0f));
		EXPECT_EQ(inWorld.GetMax(), Vector2(13.0f, 3.0f));

		node->SetRotation(90.0f);
		inWorld = renderer->GetWorldBoundingBox();
		EXPECT_NEAR(inWorld.GetMin().GetX(), 10.0f, 1e-4f);
		EXPECT_NEAR(inWorld.GetMin().GetY(), 0.0f, 1e-4f);
		EXPECT_NEAR(inWorld.GetMax().GetX(), 12.0f, 1e-4f);
		EXPECT_NEAR(inWorld.GetMax().GetY(), 4.0f, 1e-4f);
	}
}
