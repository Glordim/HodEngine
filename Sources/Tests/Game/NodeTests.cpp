#include <gtest/gtest.h>

#include <HodEngine/Game/Components/Node2dComponent.hpp>
#include <HodEngine/Game/Entity.hpp>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>

namespace hod
{
	/// @brief A hierarchy of entities, deleted children first
	class NodeTest : public ::testing::Test
	{
	protected:
		void TearDown() override
		{
			for (uint32_t index = _entities.Size(); index > 0; --index)
			{
				DefaultAllocator::GetInstance().Delete(_entities[index - 1]);
			}
		}

		Entity* NewEntity(const char* name, Entity* parent = nullptr)
		{
			Entity* entity = DefaultAllocator::GetInstance().New<Entity>(name);
			if (parent != nullptr)
			{
				entity->SetParent(parent);
			}
			_entities.PushBack(entity);
			return entity;
		}

		static Node2dComponent* AddNode(Entity* entity, const Vector2& position)
		{
			Node2dComponent* node = entity->AddComponent<Node2dComponent>();
			node->SetPosition(position);
			return node;
		}

		static void ExpectWorldPosition(Node2dComponent* node, float x, float y)
		{
			Vector2 position = node->GetWorldMatrix().GetTranslation();
			EXPECT_NEAR(position.GetX(), x, 0.0001f);
			EXPECT_NEAR(position.GetY(), y, 0.0001f);
		}

		Vector<Entity*> _entities;
	};

	// Its world matrix computed once, then again when its parent moves
	TEST_F(NodeTest, ParentMovedMovesChild)
	{
		Node2dComponent* parent = AddNode(NewEntity("Parent"), Vector2(10.0f, 0.0f));
		Node2dComponent* child = AddNode(NewEntity("Child", parent->GetOwner()), Vector2(1.0f, 0.0f));
		ExpectWorldPosition(child, 11.0f, 0.0f);

		parent->SetPosition(Vector2(20.0f, 0.0f));
		ExpectWorldPosition(child, 21.0f, 0.0f);

		child->SetPosition(Vector2(2.0f, 0.0f));
		ExpectWorldPosition(child, 22.0f, 0.0f);
		ExpectWorldPosition(parent, 20.0f, 0.0f);
	}

	// Its parent node's rotation and scale apply to its position
	TEST_F(NodeTest, ParentRotationAndScaleApply)
	{
		Node2dComponent* parent = AddNode(NewEntity("Parent"), Vector2(10.0f, 0.0f));
		Node2dComponent* child = AddNode(NewEntity("Child", parent->GetOwner()), Vector2(1.0f, 0.0f));

		parent->SetScale(Vector2(2.0f, 2.0f));
		ExpectWorldPosition(child, 12.0f, 0.0f);

		parent->SetRotation(90.0f);
		ExpectWorldPosition(child, 10.0f, 2.0f);
	}

	// Moved twice before being read, and through several levels: an invalidation stopped at a node invalidated already loses nothing
	TEST_F(NodeTest, SeveralChangesBeforeReading)
	{
		Node2dComponent* root = AddNode(NewEntity("Root"), Vector2(100.0f, 0.0f));
		Node2dComponent* child = AddNode(NewEntity("Child", root->GetOwner()), Vector2(10.0f, 0.0f));
		Node2dComponent* grandchild = AddNode(NewEntity("Grandchild", child->GetOwner()), Vector2(1.0f, 0.0f));
		ExpectWorldPosition(grandchild, 111.0f, 0.0f);

		child->SetPosition(Vector2(20.0f, 0.0f));
		root->SetPosition(Vector2(200.0f, 0.0f));
		ExpectWorldPosition(grandchild, 221.0f, 0.0f);

		root->SetPosition(Vector2(300.0f, 0.0f));
		ExpectWorldPosition(child, 320.0f, 0.0f); // The grandchild not read in between
		root->SetPosition(Vector2(400.0f, 0.0f));
		ExpectWorldPosition(grandchild, 421.0f, 0.0f);
	}

	// An entity without a node in between is skipped, its descendants still follow
	TEST_F(NodeTest, EntityWithoutNodeSkipped)
	{
		Node2dComponent* root = AddNode(NewEntity("Root"), Vector2(10.0f, 0.0f));
		Entity*          middle = NewEntity("Middle", root->GetOwner());
		Node2dComponent* grandchild = AddNode(NewEntity("Grandchild", middle), Vector2(1.0f, 0.0f));
		ExpectWorldPosition(grandchild, 11.0f, 0.0f);

		root->SetPosition(Vector2(20.0f, 0.0f));
		ExpectWorldPosition(grandchild, 21.0f, 0.0f);
	}

	// Another parent node: its world matrix in it, the one under it included
	TEST_F(NodeTest, ParentChanged)
	{
		Node2dComponent* first = AddNode(NewEntity("First"), Vector2(10.0f, 0.0f));
		Node2dComponent* second = AddNode(NewEntity("Second"), Vector2(0.0f, 5.0f));
		Node2dComponent* child = AddNode(NewEntity("Child", first->GetOwner()), Vector2(1.0f, 0.0f));
		Node2dComponent* grandchild = AddNode(NewEntity("Grandchild", child->GetOwner()), Vector2(0.0f, 1.0f));
		ExpectWorldPosition(grandchild, 11.0f, 1.0f);

		child->GetOwner()->SetParent(second->GetOwner());
		ExpectWorldPosition(child, 1.0f, 5.0f);
		ExpectWorldPosition(grandchild, 1.0f, 6.0f);

		child->GetOwner()->SetParent(WeakEntity());
		ExpectWorldPosition(grandchild, 1.0f, 1.0f);
	}

	// An entity without a node moved: the nodes under it are in another parent node
	TEST_F(NodeTest, EntityWithoutNodeParentChanged)
	{
		Node2dComponent* first = AddNode(NewEntity("First"), Vector2(10.0f, 0.0f));
		Node2dComponent* second = AddNode(NewEntity("Second"), Vector2(0.0f, 5.0f));
		Entity*          middle = NewEntity("Middle", first->GetOwner());
		Node2dComponent* grandchild = AddNode(NewEntity("Grandchild", middle), Vector2(1.0f, 0.0f));
		ExpectWorldPosition(grandchild, 11.0f, 0.0f);

		middle->SetParent(second->GetOwner());
		ExpectWorldPosition(grandchild, 1.0f, 5.0f);
	}

	// A node added to or removed from an entity in between: the nodes under it get it, or lose it, as parent node
	TEST_F(NodeTest, NodeAddedAndRemovedInBetween)
	{
		Node2dComponent* root = AddNode(NewEntity("Root"), Vector2(10.0f, 0.0f));
		Entity*          middle = NewEntity("Middle", root->GetOwner());
		Node2dComponent* grandchild = AddNode(NewEntity("Grandchild", middle), Vector2(1.0f, 0.0f));
		ExpectWorldPosition(grandchild, 11.0f, 0.0f);

		Node2dComponent* middleNode = AddNode(middle, Vector2(0.0f, 3.0f));
		ExpectWorldPosition(grandchild, 11.0f, 3.0f);

		middle->RemoveComponent(middleNode);
		ExpectWorldPosition(grandchild, 11.0f, 0.0f);
	}
}
