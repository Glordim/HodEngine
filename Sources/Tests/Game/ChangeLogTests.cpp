#include <gtest/gtest.h>

#include <HodEngine/Game/Components/Node2dComponent.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/World.hpp>
#include <HodEngine/Game/WorldSystem.hpp>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>

#include <utility>
#include <vector>

namespace hod::change_log_tests
{
	/// @brief A system reading its world's log, as a service mirroring it would; one type per instance (Index), to have two
	template<int Index>
	class ReaderSystem : public WorldSystem
	{
	public:
		explicit ReaderSystem(World& world)
		: WorldSystem(world)
		{
			EnableChangeLog();
		}

		/// @brief What it reads now
		std::vector<std::pair<Component*, ChangeKind>> Read(const std::function<void(Component&)>& onChange = nullptr)
		{
			std::vector<std::pair<Component*, ChangeKind>> changes;
			ForEachChange(
				[&](Component& component, ChangeKind kind)
				{
					changes.emplace_back(&component, kind);
					if (onChange)
					{
						onChange(component);
					}
				});
			return changes;
		}

		static const WorldSystemType& GetType()
		{
			static const WorldSystemType type {"ChangeLogReader", +[](World& world) -> WorldSystem*
			                                   { return DefaultAllocator::GetInstance().New<ReaderSystem<Index>>(world); }};
			return type;
		}

		static ReaderSystem* Get(World& world)
		{
			return static_cast<ReaderSystem*>(world.FindSystem(GetType()));
		}
	};

	using Reader = ReaderSystem<0>;
	using OtherReader = ReaderSystem<1>;

	static size_t Count(const std::vector<std::pair<Component*, ChangeKind>>& changes, Component* component, ChangeKind kind)
	{
		size_t count = 0;
		for (const auto& change : changes)
		{
			if (change.first == component && change.second == kind)
			{
				++count;
			}
		}
		return count;
	}

	/// @brief A world with its readers (systems registered before it is initialized) and its scene
	class ChangeLogTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			FrameSequencer::CreateInstance(); // For World::Init
			ASSERT_TRUE(WorldSystemRegistry::Register(Reader::GetType()));
			ASSERT_TRUE(WorldSystemRegistry::Register(OtherReader::GetType()));
			_world = DefaultAllocator::GetInstance().New<World>();
			_world->Init();
			_scene = _world->CreateScene();
		}

		void TearDown() override
		{
			DefaultAllocator::GetInstance().Delete(_world);
			WorldSystemRegistry::Unregister(OtherReader::GetType());
			WorldSystemRegistry::Unregister(Reader::GetType());
			FrameSequencer::DestroyInstance();
		}

		/// @brief Both readers read: the log can be trimmed
		void ReadAll()
		{
			Reader::Get(*_world)->Read();
			OtherReader::Get(*_world)->Read();
		}

		World* _world = nullptr;
		Scene* _scene = nullptr;
	};

	// Constructed: in effect, its node placed
	TEST_F(ChangeLogTest, Construction)
	{
		Node2dComponent* node = _scene->CreateEntity("Entity")->AddComponent<Node2dComponent>();
		auto             changes = Reader::Get(*_world)->Read();
		EXPECT_EQ(Count(changes, node, ChangeKind::Activation), 1u);
		EXPECT_EQ(Count(changes, node, ChangeKind::Transform), 1u);
		EXPECT_TRUE(Reader::Get(*_world)->Read().empty()); // Read already
	}

	// Each start or stop of its effect, through its entity or itself
	TEST_F(ChangeLogTest, Activation)
	{
		Node2dComponent* node = _scene->CreateEntity("Entity")->AddComponent<Node2dComponent>();
		Reader::Get(*_world)->Read();

		node->SetEnabled(false);
		node->SetEnabled(true);
		node->GetOwner()->SetActive(false);
		EXPECT_EQ(Count(Reader::Get(*_world)->Read(), node, ChangeKind::Activation), 3u);
	}

	// A node and those below it, once per tick: what moves, not what doesn't
	TEST_F(ChangeLogTest, TransformOfTheSubtree)
	{
		Node2dComponent* root = _scene->CreateEntity("Root")->AddComponent<Node2dComponent>();
		Entity*          child = _scene->CreateEntity("Child");
		child->SetParent(root->GetOwner());
		Node2dComponent* childNode = child->AddComponent<Node2dComponent>();
		Node2dComponent* other = _scene->CreateEntity("Other")->AddComponent<Node2dComponent>();
		Reader::Get(*_world)->Read();
		_world->AdvanceChangeTick();

		root->SetPosition(Vector2(1.0f, 0.0f));
		root->SetPosition(Vector2(2.0f, 0.0f)); // Same tick
		auto changes = Reader::Get(*_world)->Read();
		EXPECT_EQ(Count(changes, root, ChangeKind::Transform), 1u);
		EXPECT_EQ(Count(changes, childNode, ChangeKind::Transform), 1u);
		EXPECT_EQ(Count(changes, other, ChangeKind::Transform), 0u);

		_world->AdvanceChangeTick();
		root->SetPosition(Vector2(3.0f, 0.0f));
		EXPECT_EQ(Count(Reader::Get(*_world)->Read(), childNode, ChangeKind::Transform), 1u);
	}

	// Destroyed before being read: skipped
	TEST_F(ChangeLogTest, DestroyedSkipped)
	{
		Entity* entity = _scene->CreateEntity("Entity");
		entity->AddComponent<Node2dComponent>();
		_scene->DestroyEntity(entity);
		EXPECT_TRUE(Reader::Get(*_world)->Read().empty());
	}

	// Its scene removed from the world before being read (no longer constructed): skipped
	TEST_F(ChangeLogTest, RemovedSceneSkipped)
	{
		Node2dComponent* node = _scene->CreateEntity("Entity")->AddComponent<Node2dComponent>();
		ASSERT_TRUE(_world->RemoveScene(_scene));
		EXPECT_EQ(Count(Reader::Get(*_world)->Read(), node, ChangeKind::Activation), 0u);
		ASSERT_TRUE(_world->AddScene(_scene));
	}

	// Recorded while reading (a service writing back): for the next read
	TEST_F(ChangeLogTest, RecordedWhileReading)
	{
		Node2dComponent* node = _scene->CreateEntity("Entity")->AddComponent<Node2dComponent>();
		Reader::Get(*_world)->Read();
		_world->AdvanceChangeTick();
		node->SetPosition(Vector2(1.0f, 0.0f));

		auto changes = Reader::Get(*_world)->Read(
			[&](Component&)
			{
				_world->AdvanceChangeTick();
				node->SetPosition(Vector2(2.0f, 0.0f));
			});
		EXPECT_EQ(changes.size(), 1u);
		EXPECT_EQ(Reader::Get(*_world)->Read().size(), 1u);
	}

	// Each reader at its own pace; dropped at the end of the frame once all have read it
	TEST_F(ChangeLogTest, TrimmedOnceReadByAll)
	{
		Node2dComponent* node = _scene->CreateEntity("Entity")->AddComponent<Node2dComponent>();
		EXPECT_EQ(_world->GetChangeLogSize(), 2u);

		Reader::Get(*_world)->Read();
		_world->Update();
		EXPECT_EQ(_world->GetChangeLogSize(), 2u); // The other one hasn't read it
		EXPECT_EQ(Count(OtherReader::Get(*_world)->Read(), node, ChangeKind::Transform), 1u);
		_world->Update();
		EXPECT_EQ(_world->GetChangeLogSize(), 0u);

		// Its positions go on after the trim
		node->SetEnabled(false);
		EXPECT_EQ(Count(Reader::Get(*_world)->Read(), node, ChangeKind::Activation), 1u);
		EXPECT_EQ(Count(OtherReader::Get(*_world)->Read(), node, ChangeKind::Activation), 1u);
	}

	// A reader gone (its module unloaded) doesn't hold the log
	TEST_F(ChangeLogTest, ReaderGone)
	{
		_scene->CreateEntity("Entity")->AddComponent<Node2dComponent>();
		Reader::Get(*_world)->Read();
		WorldSystemRegistry::Unregister(OtherReader::GetType());
		_world->Update();
		EXPECT_EQ(_world->GetChangeLogSize(), 0u);
		ASSERT_TRUE(WorldSystemRegistry::Register(OtherReader::GetType())); // For TearDown
	}

	// Without a reader, nothing is recorded (a world no service mirrors)
	TEST(ChangeLog, NothingWithoutReader)
	{
		World  world; // Not initialized: no systems
		Scene* scene = world.CreateScene();
		Node2dComponent* node = scene->CreateEntity("Entity")->AddComponent<Node2dComponent>();
		node->SetPosition(Vector2(1.0f, 0.0f));
		EXPECT_EQ(world.GetChangeLogSize(), 0u);
	}
}
