#include <gtest/gtest.h>

#include <Tests/Game/BlockedLoadingThreads.hpp>
#include <Tests/Game/CookedResources.hpp>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/Game/Component.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/WeakComponent.hpp>
#include <HodEngine/Game/WeakEntity.hpp>
#include <HodEngine/Game/World.hpp>

#include <atomic>
#include <chrono>
#include <functional>
#include <thread>

namespace hod::scene_deletion_tests
{
	/// @brief Where it is deleted, what it does in its update
	class DeletedComponent : public Component
	{
		REFLECTED_CLASS(DeletedComponent, Component)

	public:
		~DeletedComponent() override
		{
			if (Thread::GetCurrentThreadId() != _mainThread)
			{
				++_deletedByAnotherThreadCount;
			}
			++_deletedCount; // Last: the counts read once it is reached
		}

		void OnUpdate(float /*deltaTime*/) override
		{
			if (_onUpdate)
			{
				_onUpdate();
			}
		}

		std::function<void()> _onUpdate;

		static inline std::atomic<int> _deletedCount = 0;
		static inline std::atomic<int> _deletedByAnotherThreadCount = 0;
		static inline Thread::Id       _mainThread = Thread::InvalidId;
	};

	DESCRIBE_REFLECTED_CLASS(DeletedComponent) {}

	/// @brief A world as an application's: its scenes deleted by the threads of a BackgroundScheduler
	class SceneDeletionTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			DeletedComponent::_deletedCount = 0;
			DeletedComponent::_deletedByAnotherThreadCount = 0;
			DeletedComponent::_mainThread = Thread::GetCurrentThreadId();
			_world = DefaultAllocator::GetInstance().New<World>();
		}

		void TearDown() override
		{
			DefaultAllocator::GetInstance().Delete(_world);
		}

		/// @brief A scene of the world: a parent and its children, each with a component
		Scene* CreateScene(uint32_t entityCount)
		{
			Scene*  scene = _world->CreateScene();
			Entity* parent = nullptr;
			for (uint32_t index = 0; index < entityCount; ++index)
			{
				Entity* entity = scene->CreateEntity("Entity");
				entity->AddComponent<DeletedComponent>();
				if (parent == nullptr)
				{
					parent = entity;
				}
				else
				{
					entity->SetParent(parent);
				}
			}
			return scene;
		}

		/// @brief The component of its first root entity
		static DeletedComponent* FirstRootComponent(const Scene& scene)
		{
			const Vector<Entity*> roots = scene.GetRootEntities();
			return roots[0]->GetComponent<DeletedComponent>();
		}

		/// @return false if they aren't after a while
		static bool WaitUntilDeleted(int count)
		{
			const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
			while (DeletedComponent::_deletedCount < count && std::chrono::steady_clock::now() < end)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
			return DeletedComponent::_deletedCount == count;
		}

		CookedResources _resources; // Its BackgroundScheduler, before the world
		World*          _world = nullptr;
	};

	// Its entities' lives ended and the references to them null at once, its deletion by a thread of the scheduler
	TEST_F(SceneDeletionTest, DeletedInTheBackground)
	{
		Scene*                          scene = CreateScene(3);
		Entity*                         parent = FirstRootComponent(*scene)->GetOwner();
		Entity*                         child = parent->GetChild(0);
		WeakEntity                      parentReference(parent);
		WeakEntity                      childReference(child);
		WeakComponent<DeletedComponent> componentReference(child->GetComponent<DeletedComponent>());
		ASSERT_NE(componentReference.Get(), nullptr);

		_world->DestroyScene(scene);
		EXPECT_EQ(parentReference.Get(), nullptr);
		EXPECT_EQ(childReference.Get(), nullptr);
		EXPECT_EQ(componentReference.Get(), nullptr);
		EXPECT_TRUE(_world->GetScenes().Empty());

		EXPECT_TRUE(WaitUntilDeleted(3));
		EXPECT_EQ(DeletedComponent::_deletedByAnotherThreadCount, 3);
	}

	// From the update of one of its components: ended at once, handed over at the end of the frame
	TEST_F(SceneDeletionTest, DestroyedFromItsOwnUpdate)
	{
		_world->Play();
		Scene*                          scene = CreateScene(2);
		DeletedComponent*               destroyer = FirstRootComponent(*scene);
		WeakComponent<DeletedComponent> reference(destroyer);
		destroyer->_onUpdate = [this, scene]() { _world->DestroyScene(scene); };

		_world->Update();
		EXPECT_EQ(reference.Get(), nullptr);
		EXPECT_TRUE(WaitUntilDeleted(2));
		EXPECT_EQ(DeletedComponent::_deletedByAnotherThreadCount, 2);
	}

	// Its world destroyed first (the modules' code may go after it): its deletion waited for, its job not started run by the world's thread
	TEST_F(SceneDeletionTest, WaitedForByItsWorld)
	{
		Scene*                scene = CreateScene(2);
		BlockedLoadingThreads blocked(_resources);
		_world->DestroyScene(scene); // Queued: the threads are busy
		EXPECT_EQ(DeletedComponent::_deletedCount, 0);

		DefaultAllocator::GetInstance().Delete(_world);
		_world = DefaultAllocator::GetInstance().New<World>(); // For TearDown
		EXPECT_EQ(DeletedComponent::_deletedCount, 2);
		EXPECT_EQ(DeletedComponent::_deletedByAnotherThreadCount, 0); // By this thread
	}

	// Referenced from another scene: null at once for it, its update going on
	TEST_F(SceneDeletionTest, ReferencedFromAnotherScene)
	{
		_world->Play();
		Scene*                          doomed = CreateScene(1);
		Scene*                          kept = CreateScene(1);
		WeakComponent<DeletedComponent> reference(FirstRootComponent(*doomed));
		int                             seenNullCount = 0;
		FirstRootComponent(*kept)->_onUpdate = [&]()
		{
			if (reference.Get() == nullptr)
			{
				++seenNullCount;
			}
		};

		_world->DestroyScene(doomed);
		_world->Update();
		EXPECT_EQ(seenNullCount, 1);
		EXPECT_TRUE(WaitUntilDeleted(1));
	}
}
