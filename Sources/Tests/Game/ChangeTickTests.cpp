#include <gtest/gtest.h>

#include <HodEngine/Game/Components/Node2dComponent.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/World.hpp>
#include <HodEngine/Game/WorldSystem.hpp>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>

namespace hod
{
	/// @brief A world (not initialized: no frame job needed) and its scene, its entities constructed as they are created
	class ChangeTickTest : public ::testing::Test
	{
	protected:
		/// @brief As a service would do: its own objects, the tick of its last synchronization
		struct Consumer
		{
			/// @param onSync Called for each node synchronized (may change nodes)
			template<typename _Function_>
			uint32_t Sync(World& world, _Function_&& onSync)
			{
				uint32_t count = 0;
				uint64_t tick = world.AdvanceChangeTick();
				for (NodeComponent* node : _nodes)
				{
					if (node->GetChangedTick() > _lastSyncTick)
					{
						++count;
						onSync(*node);
					}
				}
				_lastSyncTick = tick;
				return count;
			}

			uint32_t Sync(World& world)
			{
				return Sync(world, [](NodeComponent&) {});
			}

			Vector<NodeComponent*> _nodes;
			uint64_t               _lastSyncTick = 0;
		};

		void SetUp() override
		{
			_world = DefaultAllocator::GetInstance().New<World>();
			_scene = DefaultAllocator::GetInstance().New<Scene>();
			_world->AddScene(_scene);
		}

		void TearDown() override
		{
			_world->RemoveScene(_scene);
			DefaultAllocator::GetInstance().Delete(_scene);
			DefaultAllocator::GetInstance().Delete(_world);
		}

		Entity* NewEntity(const char* name, Entity* parent = nullptr)
		{
			Entity* entity = _scene->CreateEntity(name);
			if (parent != nullptr)
			{
				entity->SetParent(parent);
			}
			return entity;
		}

		Node2dComponent* NewNode(const char* name, Entity* parent = nullptr)
		{
			return NewEntity(name, parent)->AddComponent<Node2dComponent>();
		}

		/// @brief Whether it changed since the last call
		bool HasChanged(NodeComponent* node)
		{
			Consumer consumer;
			consumer._nodes.PushBack(node);
			consumer._lastSyncTick = _lastTick;
			return consumer.Sync(*_world) == 1;
		}

		void Advance()
		{
			_lastTick = _world->AdvanceChangeTick();
		}

		World*   _world = nullptr;
		Scene*   _scene = nullptr;
		uint64_t _lastTick = 0;
	};

	// Constructed: to synchronize the first time, then no more
	TEST_F(ChangeTickTest, ConstructedNodeIsChanged)
	{
		Consumer consumer;
		consumer._nodes.PushBack(NewNode("Root"));
		EXPECT_EQ(consumer.Sync(*_world), 1u);
		EXPECT_EQ(consumer.Sync(*_world), 0u);

		consumer._nodes.PushBack(NewNode("Later"));
		EXPECT_EQ(consumer.Sync(*_world), 1u);
		EXPECT_EQ(consumer.Sync(*_world), 0u);
	}

	// The node and those below it, an entity without a node in between skipped; not its parent nor the others
	TEST_F(ChangeTickTest, ChangeReachesTheSubtree)
	{
		Node2dComponent* root = NewNode("Root");
		Node2dComponent* child = NewNode("Child", root->GetOwner());
		Node2dComponent* grandchild = NewNode("Grandchild", NewEntity("Middle", child->GetOwner()));
		Node2dComponent* other = NewNode("Other", root->GetOwner());
		Advance();

		child->SetPosition(Vector2(1.0f, 0.0f));
		EXPECT_FALSE(HasChanged(root));
		EXPECT_TRUE(HasChanged(child));
		EXPECT_TRUE(HasChanged(grandchild));
		EXPECT_FALSE(HasChanged(other));
	}

	// The matrices never read in between (all still invalidated): a later change still reaches the subtree
	TEST_F(ChangeTickTest, ChangedAgainWithoutBeingRead)
	{
		Node2dComponent* root = NewNode("Root");
		Node2dComponent* child = NewNode("Child", root->GetOwner());
		for (int index = 0; index < 3; ++index)
		{
			Advance();
			root->SetPosition(Vector2(static_cast<float>(index), 0.0f));
			EXPECT_TRUE(HasChanged(root));
			EXPECT_TRUE(HasChanged(child));
		}
	}

	// Read between two changes of the same tick: the matrix is right, the change still to synchronize
	TEST_F(ChangeTickTest, ReadBetweenTwoChanges)
	{
		Node2dComponent* root = NewNode("Root");
		Node2dComponent* child = NewNode("Child", root->GetOwner());
		Advance();

		root->SetPosition(Vector2(1.0f, 0.0f));
		EXPECT_NEAR(child->GetWorldMatrix().GetTranslation().GetX(), 1.0f, 0.0001f);
		root->SetPosition(Vector2(2.0f, 0.0f));
		EXPECT_NEAR(child->GetWorldMatrix().GetTranslation().GetX(), 2.0f, 0.0001f);
		EXPECT_TRUE(HasChanged(child));
	}

	// Each at its own rate: several changes are synchronized once, one's synchronization takes nothing from the other
	TEST_F(ChangeTickTest, ConsumersAreIndependent)
	{
		Node2dComponent* root = NewNode("Root");
		Consumer         fast;
		Consumer         slow;
		fast._nodes.PushBack(root);
		slow._nodes.PushBack(root);
		fast.Sync(*_world);
		slow.Sync(*_world);

		for (int index = 0; index < 3; ++index)
		{
			root->SetPosition(Vector2(static_cast<float>(index), 0.0f));
			EXPECT_EQ(fast.Sync(*_world), 1u);
			EXPECT_EQ(fast.Sync(*_world), 0u);
		}
		EXPECT_EQ(slow.Sync(*_world), 1u);
		EXPECT_EQ(slow.Sync(*_world), 0u);
	}

	// A parent moved while synchronizing, its child gone through already: the child is synchronized next time
	TEST_F(ChangeTickTest, ChangeWhileSynchronizing)
	{
		Node2dComponent* root = NewNode("Root");
		Node2dComponent* child = NewNode("Child", root->GetOwner());
		Consumer         consumer;
		consumer._nodes.PushBack(child); // Before its parent
		consumer._nodes.PushBack(root);
		consumer.Sync(*_world);

		root->SetPosition(Vector2(1.0f, 0.0f));
		consumer.Sync(*_world,
		              [root](NodeComponent& node)
		              {
			              if (&node == root)
			              {
				              root->SetPosition(Vector2(2.0f, 0.0f));
			              }
		              });
		EXPECT_EQ(consumer.Sync(*_world), 2u);
		EXPECT_EQ(consumer.Sync(*_world), 0u);
	}

	// A consumer writes a node (the physics a dynamic body's): the others see it, and its children are to synchronize for the writer too
	TEST_F(ChangeTickTest, WriteOfAConsumerReachesTheChildren)
	{
		Node2dComponent* body = NewNode("Dynamic");
		Node2dComponent* childBody = NewNode("Kinematic", body->GetOwner());
		Consumer         physics; // Doesn't push the dynamic body's node
		Consumer         renderer;
		physics._nodes.PushBack(childBody);
		renderer._nodes.PushBack(body);
		physics.Sync(*_world);
		renderer.Sync(*_world);

		body->SetPosition(Vector2(1.0f, 0.0f));
		EXPECT_EQ(physics.Sync(*_world), 1u);
		EXPECT_EQ(renderer.Sync(*_world), 1u);
	}

	// Under a parent changed at the same tick already: changed with its subtree, then again with its new parent
	TEST_F(ChangeTickTest, ParentChanged)
	{
		Node2dComponent* parent = NewNode("Parent");
		Node2dComponent* child = NewNode("Child");
		Node2dComponent* grandchild = NewNode("Grandchild", child->GetOwner());
		Advance();

		parent->SetPosition(Vector2(1.0f, 0.0f));
		EXPECT_FALSE(HasChanged(child));
		child->GetOwner()->SetParent(parent->GetOwner());
		EXPECT_TRUE(HasChanged(child));
		EXPECT_TRUE(HasChanged(grandchild));

		Advance();
		parent->SetPosition(Vector2(2.0f, 0.0f));
		EXPECT_TRUE(HasChanged(child));
		EXPECT_TRUE(HasChanged(grandchild));
	}

	// The nodes below are changed, they have another parent node
	TEST_F(ChangeTickTest, NodeAddedAndRemovedInBetween)
	{
		Node2dComponent* root = NewNode("Root");
		Entity*          middle = NewEntity("Middle", root->GetOwner());
		Node2dComponent* grandchild = NewNode("Grandchild", middle);
		Advance();
		Node2dComponent* middleNode = middle->AddComponent<Node2dComponent>();
		EXPECT_TRUE(HasChanged(middleNode));
		EXPECT_TRUE(HasChanged(grandchild));

		Advance();
		middle->RemoveComponent(middleNode);
		EXPECT_TRUE(HasChanged(grandchild));
		EXPECT_FALSE(HasChanged(root));
	}

	// The scenes the world creates itself are in it: their nodes' changes are dated too
	TEST_F(ChangeTickTest, WorldsOwnScenes)
	{
		Entity* persistent = _world->CreateEntity("Persistent");
		Entity* created = _world->CreateScene()->CreateEntity("Created");
		for (Entity* entity : {persistent, created})
		{
			Node2dComponent* node = entity->AddComponent<Node2dComponent>();
			EXPECT_TRUE(HasChanged(node));
			Advance();
			EXPECT_FALSE(HasChanged(node));
			node->SetPosition(Vector2(1.0f, 0.0f));
			EXPECT_TRUE(HasChanged(node));
		}
		_world->DestroyEntity(persistent);
	}

	/// @brief Counts its OnSynchronize
	class SyncCountingWorldSystem : public WorldSystem
	{
	public:
		using WorldSystem::WorldSystem;

		void OnSynchronize() override
		{
			++_syncCount;
		}

		static const WorldSystemType& GetType()
		{
			static const WorldSystemType type {"SyncCounting", +[](World& world) -> WorldSystem*
			                                   { return DefaultAllocator::GetInstance().New<SyncCountingWorldSystem>(world); }};
			return type;
		}

		static inline int _syncCount = 0;
	};

	// Each frame, played or not: the editor's edits reach the services
	TEST(ChangeTickWorldTest, SyncedEachFrameNotPlaying)
	{
		FrameSequencer::CreateInstance(); // For World::Init
		SyncCountingWorldSystem::_syncCount = 0;
		ASSERT_TRUE(WorldSystemRegistry::Register(SyncCountingWorldSystem::GetType()));
		World* world = DefaultAllocator::GetInstance().New<World>();
		world->Init();
		EXPECT_FALSE(world->GetEditorPlaying());

		world->Update();
		world->Update();
		EXPECT_EQ(SyncCountingWorldSystem::_syncCount, 2);

		DefaultAllocator::GetInstance().Delete(world);
		WorldSystemRegistry::Unregister(SyncCountingWorldSystem::GetType());
		FrameSequencer::DestroyInstance();
	}
}
