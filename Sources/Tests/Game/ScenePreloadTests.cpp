#include <gtest/gtest.h>

#include "BlockedLoadingThreads.hpp"
#include "CookedResources.hpp"

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/Stream/MemoryStream.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>
#include <HodEngine/Game/Component.hpp>
#include <HodEngine/Game/ComponentFactory.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/SceneLoad.hpp>
#include <HodEngine/Game/ScenePreload.hpp>
#include <HodEngine/Game/SceneResource.hpp>
#include <HodEngine/Game/StartupSettings.hpp>
#include <HodEngine/Game/World.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace hod::scene_preload_tests
{
	namespace
	{
		/// @brief Closed until opened, by any thread
		class Gate
		{
		public:
			void Open()
			{
				{
					std::scoped_lock lock(_mutex);
					_open = true;
				}
				_condition.notify_all();
			}

			void Wait()
			{
				std::unique_lock lock(_mutex);
				EXPECT_TRUE(_condition.wait_for(lock, std::chrono::seconds(10), [this]() { return _open; }));
			}

		private:
			std::mutex              _mutex;
			std::condition_variable _condition;
			bool                    _open = false;
		};
	}

	/// @brief Stands for a texture, a sound...
	class PreloadedResource : public Resource
	{
		REFLECTED_CLASS(PreloadedResource, Resource)

	public:
		PreloadedResource()
		{
			++_aliveCount; // Made even when its file is missing
		}

		~PreloadedResource() override
		{
			--_aliveCount;
		}

		bool Initialize(const ResourceContainer& /*resourceContainer*/) override
		{
			++_loadedCount;
			if (_onInitialize != nullptr)
			{
				_onInitialize(*this);
			}
			return true;
		}

		static inline std::atomic<int>                        _aliveCount = 0;
		static inline std::atomic<int>                        _loadedCount = 0;
		static inline std::function<void(PreloadedResource&)> _onInitialize = nullptr;
	};

	DESCRIBE_REFLECTED_CLASS(PreloadedResource) {}

	class PreloadedComponent : public Component
	{
		REFLECTED_CLASS(PreloadedComponent, Component)

	public:
		PreloadedComponent()
		{
			++_aliveCount;
			_readThread = Thread::GetCurrentThreadId();
			if (_onCreated != nullptr)
			{
				_onCreated();
			}
		}

		~PreloadedComponent() override
		{
			--_aliveCount;
			_deletedThread = Thread::GetCurrentThreadId();
		}

		void OnConstruct() override
		{
			++_constructedCount;
			_loadedWhenConstructed = _mandatory.IsLoaded();
		}

		void OnAwake() override
		{
			++_awakeCount;
		}

		void OnUpdate(float /*deltaTime*/) override
		{
			++_updateCount;
		}

		ResourceRef<PreloadedResource>     _mandatory;
		SoftResourceRef<PreloadedResource> _soft;
		bool                               _loadedWhenConstructed = false;

		static inline std::atomic<int>        _aliveCount = 0;
		static inline std::atomic<int>        _constructedCount = 0;
		static inline std::atomic<int>        _awakeCount = 0;
		static inline std::atomic<int>        _updateCount = 0;
		static inline std::atomic<Thread::Id> _readThread = Thread::InvalidId;
		static inline std::atomic<Thread::Id> _deletedThread = Thread::InvalidId;
		static inline std::function<void()>   _onCreated = nullptr; // As the scene is read
	};

	DESCRIBE_REFLECTED_CLASS(PreloadedComponent)
	{
		HOD_PROPERTY(_mandatory);
		HOD_PROPERTY(_soft);
	}

	class ScenePreloadTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			ComponentFactory::CreateInstance();
			ComponentFactory::GetInstance()->Register<PreloadedComponent>();
			ResetCounts();
		}

		void TearDown() override
		{
			PreloadedResource::_onInitialize = nullptr;
			PreloadedComponent::_onCreated = nullptr;
			ResourceManager::GetInstance()->DestroyReleasedResources();
			EXPECT_EQ(PreloadedComponent::_aliveCount, 0);
			EXPECT_EQ(PreloadedResource::_aliveCount, 0);
			ComponentFactory::DestroyInstance();
		}

		static void ResetCounts()
		{
			PreloadedResource::_loadedCount = 0;
			PreloadedResource::_onInitialize = nullptr;
			PreloadedComponent::_onCreated = nullptr;
			PreloadedComponent::_constructedCount = 0;
			PreloadedComponent::_awakeCount = 0;
			PreloadedComponent::_updateCount = 0;
			PreloadedComponent::_readThread = Thread::InvalidId;
			PreloadedComponent::_deletedThread = Thread::InvalidId;
		}

		UID CookResource()
		{
			ResourceContainer container;
			return _resources.Save(container);
		}

		/// @brief This scene document, cooked as the SceneCooker does
		UID Cook(Document& document)
		{
			MemoryStream       stream;
			DocumentWriterJson writer;
			writer.Write(document, stream);
			stream.Seek(0, Stream::SeekOrigin::Begin);
			ResourceContainer container;
			container.SetDataBlock("Entities", stream, false);
			return _resources.Save(container);
		}

		/// @brief A scene of an entity per mandatory reference, the first one with a soft reference too
		SoftResourceRef<SceneResource> CookScene(const Vector<UID>& mandatory, const UID& soft = UID::INVALID_UID)
		{
			Document document;
			{
				Scene scene;
				for (uint32_t index = 0; index < mandatory.Size(); ++index)
				{
					PreloadedComponent* component = scene.CreateEntity("Entity")->AddComponent<PreloadedComponent>();
					component->_mandatory.SetUid(mandatory[index]); // Loaded to write it
					if (index == 0)
					{
						component->_soft.SetUid(soft);
					}
				}
				EXPECT_TRUE(scene.SerializeInDocument(document.GetRootNode()));
			}
			ResourceManager::GetInstance()->DestroyReleasedResources();
			EXPECT_EQ(PreloadedResource::_aliveCount, 0);
			ResetCounts();

			SoftResourceRef<SceneResource> reference;
			reference.SetUid(Cook(document));
			return reference;
		}

		/// @brief A scene of resources gated: the loading of the one at gatedIndex stops at the gate until it is opened
		SoftResourceRef<SceneResource> CookGatedScene(uint32_t count, uint32_t gatedIndex, Gate& started, Gate& gate)
		{
			Vector<UID> uids;
			for (uint32_t index = 0; index < count; ++index)
			{
				uids.PushBack(CookResource());
			}
			SoftResourceRef<SceneResource> scene = CookScene(uids);
			const UID gated = uids[gatedIndex];
			PreloadedResource::_onInitialize = [gated, &started, &gate](PreloadedResource& resource)
			{
				if (resource.GetUid() == gated)
				{
					started.Open();
					gate.Wait();
				}
			};
			return scene;
		}

		static void Delete(Scene* scene)
		{
			DefaultAllocator::GetInstance().Delete(scene);
		}

		CookedResources _resources; // Before what references them
	};

	// The scene read and what it references loaded by another thread while the frames go; added to a world, nothing left to load
	TEST_F(ScenePreloadTest, PreparedInTheBackground)
	{
		ScenePreload preload;
		EXPECT_FALSE(preload.IsReady());
		EXPECT_FLOAT_EQ(preload.GetProgress(), 0.0f);
		EXPECT_EQ(preload.TakeScene(), nullptr); // Nothing prepared

		SoftResourceRef<SceneResource> scene = CookScene({CookResource(), CookResource()}, CookResource());
		preload.Start(scene);
		ASSERT_TRUE(RunFramesUntil([&preload]() { return preload.IsReady(); }));
		EXPECT_FALSE(preload.HasFailed());
		EXPECT_FLOAT_EQ(preload.GetProgress(), 1.0f);
		EXPECT_EQ(PreloadedResource::_loadedCount, 2); // Not the soft one
		EXPECT_NE(PreloadedComponent::_readThread.load(), Thread::GetCurrentThreadId());
		EXPECT_EQ(PreloadedComponent::_constructedCount, 0);

		preload.Start(scene); // Ready: nothing done
		EXPECT_TRUE(preload.IsReady());

		Scene* taken = preload.TakeScene();
		ASSERT_NE(taken, nullptr);
		EXPECT_FALSE(preload.IsReady());
		EXPECT_EQ(taken->GetEntities().size(), 2u);

		World world;
		world.AddScene(taken);
		EXPECT_EQ(PreloadedComponent::_constructedCount, 2);
		for (const auto& pair : taken->GetEntities())
		{
			EXPECT_TRUE(pair.second->GetComponent<PreloadedComponent>()->_loadedWhenConstructed);
		}
		EXPECT_EQ(PreloadedResource::_loadedCount, 2); // Nothing loaded by AddScene
	}

	// What it references is counted as it arrives, the scene ready once all of it is there
	TEST_F(ScenePreloadTest, Progress)
	{
		Gate                           started;
		Gate                           gate;
		SoftResourceRef<SceneResource> scene = CookGatedScene(4, 3, started, gate); // Wherever it is among the references, whatever the thread loading it

		ScenePreload preload;
		preload.Start(scene);
		started.Wait();
		ASSERT_TRUE(RunFramesUntil([&preload]() { return preload.GetProgress() > 0.0f; }));
		EXPECT_FALSE(preload.IsReady());
		EXPECT_LT(preload.GetProgress(), 1.0f);

		gate.Open();
		ASSERT_TRUE(RunFramesUntil([&preload]() { return preload.IsReady(); }));
		EXPECT_FLOAT_EQ(preload.GetProgress(), 1.0f);
		Delete(preload.TakeScene());
	}

	// Waited for before a thread got to it: prepared by the thread waiting (a hitch, never a deadlock); TakeScene waits as Wait
	TEST_F(ScenePreloadTest, WaitedFor)
	{
		SoftResourceRef<SceneResource> scene = CookScene({CookResource(), CookResource()});
		{
			BlockedLoadingThreads blocked(_resources); // Its job stays queued
			ScenePreload          preload;
			preload.Start(scene);
			EXPECT_FALSE(preload.IsReady());
			preload.Wait();
			EXPECT_TRUE(preload.IsReady());
			EXPECT_EQ(PreloadedComponent::_readThread.load(), Thread::GetCurrentThreadId());
			Delete(preload.TakeScene());

			ScenePreload taken;
			taken.Start(scene);
			Scene* takenScene = taken.TakeScene();
			EXPECT_NE(takenScene, nullptr);
			Delete(takenScene);
		}
	}

	// Canceled before its preparation starts: never done
	TEST_F(ScenePreloadTest, CanceledBeforeItStarts)
	{
		SoftResourceRef<SceneResource> scene = CookScene({CookResource()});
		ScenePreload                   preload;
		{
			BlockedLoadingThreads blocked(_resources);
			preload.Start(scene);
			preload.Cancel();
			EXPECT_FALSE(preload.IsReady());
			EXPECT_FALSE(preload.HasFailed());
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
		EXPECT_EQ(PreloadedComponent::_readThread.load(), Thread::InvalidId);
		EXPECT_EQ(PreloadedResource::_loadedCount, 0);
		EXPECT_EQ(preload.TakeScene(), nullptr);
	}

	// Canceled while it is prepared: Cancel doesn't wait, the scene dropped once done by its thread, its resources released
	TEST_F(ScenePreloadTest, CanceledWhilePrepared)
	{
		Gate                           started;
		Gate                           gate;
		SoftResourceRef<SceneResource> scene = CookGatedScene(3, 0, started, gate);

		ScenePreload preload;
		preload.Start(scene);
		started.Wait();
		preload.Cancel(); // Its job blocked at the gate: it would never return if it waited
		EXPECT_FALSE(preload.IsReady());

		gate.Open();
		ASSERT_TRUE(RunFramesUntil([]() { return PreloadedComponent::_aliveCount == 0 && PreloadedResource::_aliveCount == 0; }));
		EXPECT_NE(PreloadedComponent::_deletedThread.load(), Thread::GetCurrentThreadId());
		EXPECT_FALSE(preload.IsReady());
		EXPECT_EQ(preload.TakeScene(), nullptr);
	}

	// Canceled while its scene is read: what it references never loaded
	TEST_F(ScenePreloadTest, CanceledWhileRead)
	{
		SoftResourceRef<SceneResource> scene = CookScene({CookResource(), CookResource()});
		Gate                           started;
		Gate                           gate;
		std::atomic<bool>              once = false;
		PreloadedComponent::_onCreated = [&]()
		{
			if (once.exchange(true) == false)
			{
				started.Open();
				gate.Wait();
			}
		};

		ScenePreload preload;
		preload.Start(scene);
		started.Wait();
		preload.Cancel();
		gate.Open();
		ASSERT_TRUE(RunFramesUntil([]() { return PreloadedComponent::_aliveCount == 0; }));
		EXPECT_EQ(PreloadedResource::_loadedCount, 0);
		EXPECT_FALSE(preload.IsReady());
	}

	// Canceled then started again before its preparation is over (back and forth at a limit): it goes on, nothing read twice
	TEST_F(ScenePreloadTest, CanceledThenStartedAgain)
	{
		Gate                           started;
		Gate                           gate;
		SoftResourceRef<SceneResource> scene = CookGatedScene(3, 0, started, gate);

		ScenePreload preload;
		preload.Start(scene);
		started.Wait();
		preload.Cancel();
		preload.Start(scene);
		gate.Open();
		ASSERT_TRUE(RunFramesUntil([&preload]() { return preload.IsReady(); }));
		EXPECT_EQ(PreloadedResource::_loadedCount, 3);
		Scene* taken = preload.TakeScene();
		ASSERT_NE(taken, nullptr);
		EXPECT_EQ(taken->GetEntities().size(), 3u);
		Delete(taken);
	}

	// Destroyed while it is prepared: waits for its preparation, which drops the scene
	TEST_F(ScenePreloadTest, DestroyedWhilePrepared)
	{
		Gate                           started;
		Gate                           gate;
		SoftResourceRef<SceneResource> scene = CookGatedScene(3, 0, started, gate);
		std::thread                    opener;
		{
			ScenePreload preload;
			preload.Start(scene);
			started.Wait();
			opener = std::thread(
				[&gate]()
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(50));
					gate.Open();
				});
		}
		EXPECT_EQ(PreloadedComponent::_aliveCount, 0); // Dropped before the destructor returned
		opener.join();
	}

	// Another scene started while one is prepared: the first one canceled, waited for, the second one prepared
	TEST_F(ScenePreloadTest, AnotherSceneStarted)
	{
		Gate                           started;
		Gate                           gate;
		SoftResourceRef<SceneResource> first = CookGatedScene(2, 0, started, gate);
		std::function<void(PreloadedResource&)> onInitialize = PreloadedResource::_onInitialize;
		SoftResourceRef<SceneResource>          second = CookScene({CookResource(), CookResource(), CookResource()});
		PreloadedResource::_onInitialize = onInitialize;

		ScenePreload preload;
		preload.Start(first);
		started.Wait();
		std::thread opener(
			[&gate]()
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(50));
				gate.Open();
			});
		preload.Start(second);
		opener.join();
		ASSERT_TRUE(RunFramesUntil([&preload]() { return preload.IsReady(); }));
		Scene* taken = preload.TakeScene();
		ASSERT_NE(taken, nullptr);
		EXPECT_EQ(taken->GetEntities().size(), 3u);
		Delete(taken);
	}

	// Started again once taken: another scene, read again
	TEST_F(ScenePreloadTest, StartedAgainOnceTaken)
	{
		SoftResourceRef<SceneResource> scene = CookScene({CookResource()});
		ScenePreload                   preload;
		preload.Start(scene);
		Scene* first = preload.TakeScene();
		preload.Start(scene);
		Scene* second = preload.TakeScene();
		ASSERT_NE(first, nullptr);
		ASSERT_NE(second, nullptr);
		EXPECT_NE(first, second);
		Delete(first);
		Delete(second);
	}

	// A scene that can't be read: failed, TakeScene null; a reference missing only gives an error, the scene is ready
	TEST_F(ScenePreloadTest, Failed)
	{
		ScenePreload                   preload;
		SoftResourceRef<SceneResource> missing;
		missing.SetUid(UID::GenerateUID());
		preload.Start(missing);
		ASSERT_TRUE(RunFramesUntil([&preload]() { return preload.HasFailed(); }));
		EXPECT_FALSE(preload.IsReady());
		EXPECT_EQ(preload.TakeScene(), nullptr);
		EXPECT_FALSE(preload.HasFailed()); // Taken: nothing prepared anymore

		// An instance of a missing prefab
		Document      document;
		DocumentNode& entityNode = document.GetRootNode().AddChild("Entities").AddChild("");
		entityNode.AddChild("_localId").SetInteger(1);
		DocumentNode& instanceNode = entityNode.AddChild("PrefabInstance");
		UID           missingPrefab = UID::GenerateUID();
		Serializer::Serialize(missingPrefab, instanceNode.AddChild("UID"));
		instanceNode.AddChild("Overrides").SetType(DocumentNode::Type::Array);
		SoftResourceRef<SceneResource> withMissingPrefab;
		withMissingPrefab.SetUid(Cook(document));
		preload.Start(withMissingPrefab);
		ASSERT_TRUE(RunFramesUntil([&preload]() { return preload.HasFailed(); }));

		// A reference missing: an error, the scene ready
		SoftResourceRef<SceneResource> withMissingReference = CookScene({UID::GenerateUID(), CookResource()});
		preload.Start(withMissingReference);
		ASSERT_TRUE(RunFramesUntil([&preload]() { return preload.IsReady(); }));
		EXPECT_EQ(PreloadedResource::_loadedCount, 1);
		Delete(preload.TakeScene());
	}

	/// @brief Calls what it is given in its update (in a scene made by the test, not loaded)
	class UpdatingComponent : public Component
	{
		REFLECTED_CLASS(UpdatingComponent, Component)

	public:
		void OnUpdate(float /*deltaTime*/) override
		{
			if (_onUpdate)
			{
				_onUpdate();
			}
		}

		std::function<void()> _onUpdate;
	};

	DESCRIBE_REFLECTED_CLASS(UpdatingComponent) {}

	/// @brief Scenes loaded into a world (World::LoadScene), the world updated as by the application's loop
	class SceneLoadTest : public ScenePreloadTest
	{
	protected:
		void SetUp() override
		{
			ScenePreloadTest::SetUp();
			_world = DefaultAllocator::GetInstance().New<World>();
		}

		void TearDown() override
		{
			DefaultAllocator::GetInstance().Delete(_world); // Before the counts are checked
			_world = nullptr;
			ScenePreloadTest::TearDown();
		}

		/// @brief The frames until it is true, the world updated in each
		template<typename _Condition_>
		bool UpdateUntil(_Condition_&& condition)
		{
			return RunFramesUntil(
				[this, &condition]()
				{
					_world->Update();
					return condition();
				});
		}

		/// @brief Its progress at 1, its world not updated meanwhile, then a moment for its preparation to be over
		static bool WaitUntilPrepared(const SceneLoad& load)
		{
			const bool prepared = RunFramesUntil([&load]() { return load.GetProgress() >= 1.0f; });
			std::this_thread::sleep_for(std::chrono::milliseconds(50));
			return prepared;
		}

		World* _world = nullptr;
	};

	// Prepared in the background, added by the world's next update once ready, not before: nothing left to load
	TEST_F(SceneLoadTest, AddedByTheWorldOnceReady)
	{
		SceneLoad none;
		EXPECT_FALSE(none.IsLoading());
		EXPECT_FALSE(none.IsLoaded());
		EXPECT_EQ(none.GetScene(), nullptr);

		SceneLoad load = _world->LoadScene(CookScene({CookResource(), CookResource()}));
		EXPECT_TRUE(load.IsLoading());
		ASSERT_TRUE(WaitUntilPrepared(load));
		EXPECT_TRUE(load.IsLoading()); // Ready, not added yet: by the world's update
		EXPECT_FALSE(load.IsLoaded());
		EXPECT_EQ(load.GetScene(), nullptr);
		EXPECT_TRUE(_world->GetScenes().Empty());
		EXPECT_NE(PreloadedComponent::_readThread.load(), Thread::GetCurrentThreadId());
		EXPECT_EQ(PreloadedComponent::_constructedCount, 0);

		ASSERT_TRUE(UpdateUntil([&load]() { return load.IsLoaded(); }));
		EXPECT_FALSE(load.IsLoading());
		EXPECT_FALSE(load.HasFailed());
		EXPECT_FLOAT_EQ(load.GetProgress(), 1.0f);
		ASSERT_EQ(_world->GetScenes().Size(), 1u);
		EXPECT_EQ(load.GetScene(), _world->GetScenes()[0]);
		EXPECT_EQ(PreloadedComponent::_constructedCount, 2);
		for (const std::pair<const uint64_t, Entity*>& pair : load.GetScene()->GetEntities())
		{
			EXPECT_TRUE(pair.second->GetComponent<PreloadedComponent>()->_loadedWhenConstructed);
		}
		EXPECT_EQ(PreloadedResource::_loadedCount, 2); // Nothing loaded by its addition
	}

	// Its handle ignored: added all the same
	TEST_F(SceneLoadTest, Ignored)
	{
		_world->LoadScene(CookScene({CookResource()}));
		ASSERT_TRUE(UpdateUntil([this]() { return _world->GetScenes().Size() == 1; }));
		EXPECT_EQ(PreloadedComponent::_constructedCount, 1);
	}

	// Added at the start of the world's update: in play, awaked then updated in the frame it is added
	TEST_F(SceneLoadTest, AwakedAndUpdatedInTheFrameItIsAdded)
	{
		_world->Play();
		SceneLoad load = _world->LoadScene(CookScene({CookResource(), CookResource()}));
		ASSERT_TRUE(UpdateUntil([&load]() { return load.IsLoaded(); }));
		EXPECT_EQ(PreloadedComponent::_awakeCount, 2);
		EXPECT_EQ(PreloadedComponent::_updateCount, 2);
	}

	// Canceled before its preparation starts: never read, never added
	TEST_F(SceneLoadTest, CanceledBeforeItStarts)
	{
		SoftResourceRef<SceneResource> scene = CookScene({CookResource()});
		SceneLoad                      load;
		{
			BlockedLoadingThreads blocked(_resources);
			load = _world->LoadScene(scene);
			load.Cancel();
			EXPECT_FALSE(load.IsLoading());
			EXPECT_FALSE(load.HasFailed());
			_world->Update();
		}
		for (int frame = 0; frame < 10; ++frame)
		{
			_world->Update();
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
		EXPECT_TRUE(_world->GetScenes().Empty());
		EXPECT_FALSE(load.IsLoaded());
		EXPECT_EQ(PreloadedComponent::_readThread.load(), Thread::InvalidId);
		EXPECT_EQ(PreloadedResource::_loadedCount, 0);
	}

	// Canceled while it is prepared: neither the cancel nor the world's updates wait for its preparation, dropped by its thread once done
	TEST_F(SceneLoadTest, CanceledWhilePrepared)
	{
		Gate                           started;
		Gate                           gate;
		SoftResourceRef<SceneResource> scene = CookGatedScene(3, 0, started, gate);
		SceneLoad                      load = _world->LoadScene(scene);
		started.Wait();

		std::atomic<bool> opened = false;
		std::thread       opener(
			[&opened, &gate]()
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(500));
				opened = true;
				gate.Open();
			});
		load.Cancel();
		_world->Update(); // Its preparation kept until it is over: deleting it would wait for it
		_world->Update();
		EXPECT_FALSE(opened); // Nothing waited
		opener.join();

		ASSERT_TRUE(UpdateUntil([]() { return PreloadedComponent::_aliveCount == 0 && PreloadedResource::_aliveCount == 0; }));
		EXPECT_NE(PreloadedComponent::_deletedThread.load(), Thread::GetCurrentThreadId());
		EXPECT_TRUE(_world->GetScenes().Empty());
		EXPECT_FALSE(load.IsLoaded());
	}

	// A scene that can't be read: failed, never added, not stuck; without a scene, failed at once
	TEST_F(SceneLoadTest, Failed)
	{
		SoftResourceRef<SceneResource> missing;
		missing.SetUid(UID::GenerateUID());
		SceneLoad load = _world->LoadScene(missing);
		ASSERT_TRUE(UpdateUntil([&load]() { return load.HasFailed(); }));
		EXPECT_FALSE(load.IsLoading());
		_world->Update();
		EXPECT_TRUE(load.HasFailed()); // Kept for its handles
		EXPECT_FALSE(load.IsLoaded());
		EXPECT_EQ(load.GetScene(), nullptr);
		EXPECT_TRUE(_world->GetScenes().Empty());

		SceneLoad none = _world->LoadScene(SoftResourceRef<SceneResource>());
		EXPECT_TRUE(none.HasFailed());
		EXPECT_FALSE(none.IsLoading());
	}

	// Its world destroyed while it is prepared: canceled, its preparation waited for, the handle still there
	TEST_F(SceneLoadTest, WorldDestroyedWhilePrepared)
	{
		Gate                           started;
		Gate                           gate;
		SoftResourceRef<SceneResource> scene = CookGatedScene(3, 0, started, gate);
		SceneLoad                      load = _world->LoadScene(scene);
		started.Wait();
		std::thread opener(
			[&gate]()
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(50));
				gate.Open();
			});
		DefaultAllocator::GetInstance().Delete(_world);
		_world = DefaultAllocator::GetInstance().New<World>(); // For TearDown
		EXPECT_EQ(PreloadedComponent::_aliveCount, 0); // Dropped before the world's destructor returned
		opener.join();
		EXPECT_FALSE(load.IsLoading());
		EXPECT_FALSE(load.IsLoaded());
		EXPECT_FALSE(load.HasFailed());
		EXPECT_EQ(load.GetScene(), nullptr);
	}

	// Each call is a load: the same scene twice, two scenes
	TEST_F(SceneLoadTest, SameSceneTwice)
	{
		SoftResourceRef<SceneResource> scene = CookScene({CookResource()});
		SceneLoad                      first = _world->LoadScene(scene);
		SceneLoad                      second = _world->LoadScene(scene);
		ASSERT_TRUE(UpdateUntil([&first, &second]() { return first.IsLoaded() && second.IsLoaded(); }));
		EXPECT_NE(first.GetScene(), second.GetScene());
		EXPECT_EQ(_world->GetScenes().Size(), 2u);
	}

	// Kept once added: its scene the world's as another one, Cancel doing nothing, destroyed as another one
	TEST_F(SceneLoadTest, KeptOnceAdded)
	{
		SceneLoad load = _world->LoadScene(CookScene({CookResource()}));
		ASSERT_TRUE(UpdateUntil([&load]() { return load.IsLoaded(); }));
		SceneLoad copy = load;
		copy.Cancel();
		EXPECT_TRUE(load.IsLoaded());
		ASSERT_EQ(_world->GetScenes().Size(), 1u);
		EXPECT_EQ(copy.GetScene(), _world->GetScenes()[0]);

		_world->DestroyScene(load.GetScene());
		EXPECT_TRUE(_world->GetScenes().Empty());
		EXPECT_TRUE(RunFramesUntil([]() { return PreloadedComponent::_aliveCount == 0; })); // Deleted in the background
	}

	// Asked for from an update: the update going on, the scene added by a next one
	TEST_F(SceneLoadTest, FromAnUpdate)
	{
		_world->Play();
		SoftResourceRef<SceneResource> scene = CookScene({CookResource()});
		SceneLoad                      load;
		UpdatingComponent*             loader = _world->CreateScene()->CreateEntity("Loader")->AddComponent<UpdatingComponent>();
		loader->_onUpdate = [this, &scene, &load]()
		{
			if (load.IsLoading() == false && load.IsLoaded() == false)
			{
				load = _world->LoadScene(scene);
			}
		};
		_world->Update();
		EXPECT_TRUE(load.IsLoading());
		ASSERT_TRUE(UpdateUntil([&load]() { return load.IsLoaded(); }));
		EXPECT_EQ(_world->GetScenes().Size(), 2u);
	}

	// Several ready in the same frame: all added by its update, in the order asked
	TEST_F(SceneLoadTest, AddedInTheOrderAsked)
	{
		SoftResourceRef<SceneResource> firstScene = CookScene({CookResource(), CookResource()});
		SoftResourceRef<SceneResource> secondScene = CookScene({CookResource()}); // Before the loads: it checks nothing is loaded
		SceneLoad                      first = _world->LoadScene(firstScene);
		SceneLoad                      second = _world->LoadScene(secondScene);
		ASSERT_TRUE(WaitUntilPrepared(first));
		ASSERT_TRUE(WaitUntilPrepared(second));
		EXPECT_TRUE(_world->GetScenes().Empty());

		_world->Update();
		ASSERT_EQ(_world->GetScenes().Size(), 2u);
		EXPECT_EQ(_world->GetScenes()[0], first.GetScene());
		EXPECT_EQ(_world->GetScenes()[1], second.GetScene());
	}

	/// @brief What a load calls, by its methods
	struct LoadListener
	{
		void OnLoaded(Scene& scene)
		{
			_loaded = &scene;
			++_calls;
		}

		void OnFailed()
		{
			_failed = true;
			++_calls;
		}

		Scene* _loaded = nullptr;
		bool   _failed = false;
		int    _calls = 0;
	};

	// Told once its scene is added, by the world's update: its hooks done, before the frame's updates, once; connected once added: called at once
	TEST_F(SceneLoadTest, OnLoaded)
	{
		_world->Play();
		SceneLoad       load = _world->LoadScene(CookScene({CookResource(), CookResource()}));
		int             calls = 0;
		Scene*          loadedScene = nullptr;
		int             awakeCount = -1;
		int             updateCount = -1;
		bool            loadedWhenCalled = false;
		EventConnection loaded = load.OnLoaded(
			[&](Scene& scene)
			{
				++calls;
				loadedScene = &scene;
				awakeCount = PreloadedComponent::_awakeCount;
				updateCount = PreloadedComponent::_updateCount;
				loadedWhenCalled = load.IsLoaded();
			});
		LoadListener    listener;
		EventConnection failed = load.OnFailed(&listener, &LoadListener::OnFailed);
		EXPECT_TRUE(loaded.IsConnected());
		EXPECT_TRUE(failed.IsConnected());

		ASSERT_TRUE(UpdateUntil([&load]() { return load.IsLoaded(); }));
		EXPECT_EQ(calls, 1);
		EXPECT_EQ(loadedScene, load.GetScene());
		EXPECT_EQ(awakeCount, 2);
		EXPECT_EQ(updateCount, 0);
		EXPECT_TRUE(loadedWhenCalled);
		EXPECT_FALSE(loaded.IsConnected()); // Cut once over
		EXPECT_FALSE(failed.IsConnected());
		_world->Update();
		EXPECT_EQ(calls, 1);
		EXPECT_EQ(listener._calls, 0);

		// Connected once added: called at once, nothing connected
		LoadListener    late;
		EventConnection lateLoaded = load.OnLoaded(&late, &LoadListener::OnLoaded);
		EXPECT_EQ(late._loaded, load.GetScene());
		EXPECT_FALSE(lateLoaded.IsConnected());
		EXPECT_FALSE(load.OnFailed(&late, &LoadListener::OnFailed).IsConnected());
		EXPECT_EQ(late._calls, 1);
	}

	// Told once its world finds it failed, by its update, once; connected once found: called at once. Without a scene, failed at once, told by
	// the world's next update
	TEST_F(SceneLoadTest, OnFailed)
	{
		SoftResourceRef<SceneResource> missing;
		missing.SetUid(UID::GenerateUID());
		SceneLoad       load = _world->LoadScene(missing);
		LoadListener    listener;
		EventConnection failed = load.OnFailed(&listener, &LoadListener::OnFailed);
		EventConnection loaded = load.OnLoaded(&listener, &LoadListener::OnLoaded);
		bool            failedWhenCalled = false;
		EventConnection check = load.OnFailed([&load, &failedWhenCalled]() { failedWhenCalled = load.HasFailed() && load.IsLoading() == false; });
		ASSERT_TRUE(UpdateUntil([&listener]() { return listener._calls > 0; }));
		EXPECT_TRUE(listener._failed);
		EXPECT_EQ(listener._loaded, nullptr);
		EXPECT_TRUE(failedWhenCalled);
		EXPECT_FALSE(failed.IsConnected()); // Cut once over
		EXPECT_FALSE(loaded.IsConnected());
		_world->Update();
		EXPECT_EQ(listener._calls, 1);

		// Connected once found: called at once
		LoadListener    late;
		EventConnection lateFailed = load.OnFailed(&late, &LoadListener::OnFailed);
		EXPECT_TRUE(late._failed);
		EXPECT_FALSE(lateFailed.IsConnected());
		EXPECT_FALSE(load.OnLoaded(&late, &LoadListener::OnLoaded).IsConnected());
		EXPECT_EQ(late._calls, 1);

		// Without a scene
		SceneLoad none = _world->LoadScene(SoftResourceRef<SceneResource>());
		ASSERT_TRUE(none.HasFailed());
		LoadListener    noneListener;
		EventConnection noneFailed = none.OnFailed(&noneListener, &LoadListener::OnFailed);
		EXPECT_FALSE(noneListener._failed); // Not found by its world yet
		_world->Update();
		EXPECT_TRUE(noneListener._failed);
	}

	// Canceled, by a handle or by its world's destruction, or without a load: nothing called, its connections cut
	TEST_F(SceneLoadTest, NotToldOnceCanceled)
	{
		SoftResourceRef<SceneResource> firstScene = CookScene({CookResource()});
		SoftResourceRef<SceneResource> secondScene = CookScene({CookResource()}); // Before the loads: it checks nothing is loaded
		LoadListener                   listener;

		SceneLoad none;
		EXPECT_FALSE(none.OnLoaded(&listener, &LoadListener::OnLoaded).IsConnected());
		EXPECT_FALSE(none.OnFailed(&listener, &LoadListener::OnFailed).IsConnected());

		SceneLoad       load = _world->LoadScene(firstScene);
		EventConnection loaded = load.OnLoaded(&listener, &LoadListener::OnLoaded);
		EventConnection failed = load.OnFailed(&listener, &LoadListener::OnFailed);
		load.Cancel();
		EXPECT_FALSE(loaded.IsConnected());
		EXPECT_FALSE(failed.IsConnected());
		EXPECT_FALSE(load.OnLoaded(&listener, &LoadListener::OnLoaded).IsConnected());
		EXPECT_FALSE(load.OnFailed(&listener, &LoadListener::OnFailed).IsConnected());
		for (int frame = 0; frame < 10; ++frame)
		{
			_world->Update();
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}

		// Its world destroyed while it is loading
		SceneLoad       other = _world->LoadScene(secondScene);
		EventConnection otherLoaded = other.OnLoaded(&listener, &LoadListener::OnLoaded);
		EventConnection otherFailed = other.OnFailed(&listener, &LoadListener::OnFailed);
		DefaultAllocator::GetInstance().Delete(_world);
		_world = DefaultAllocator::GetInstance().New<World>(); // For TearDown
		EXPECT_FALSE(otherLoaded.IsConnected());
		EXPECT_FALSE(otherFailed.IsConnected());
		EXPECT_EQ(listener._calls, 0);
	}

	// What it calls may destroy the scene just added (deleted at the end of the frame), cancel another load of that frame, load another scene
	// (added by a next update), let its own handles go
	TEST_F(SceneLoadTest, WhatOnLoadedCalls)
	{
		SoftResourceRef<SceneResource> firstScene = CookScene({CookResource()});
		SoftResourceRef<SceneResource> secondScene = CookScene({CookResource()});
		SoftResourceRef<SceneResource> thirdScene = CookScene({CookResource()}); // Before the loads: it checks nothing is loaded
		SceneLoad                      first = _world->LoadScene(firstScene);
		SceneLoad                      second = _world->LoadScene(secondScene);
		SceneLoad                      third;
		ASSERT_TRUE(WaitUntilPrepared(first));
		ASSERT_TRUE(WaitUntilPrepared(second));

		int             calls = 0;
		EventConnection loaded = first.OnLoaded(
			[&](Scene& scene)
			{
				++calls;
				_world->DestroyScene(&scene);
				EXPECT_TRUE(_world->GetScenes().Empty());
				second.Cancel();
				third = _world->LoadScene(thirdScene);
				first = SceneLoad(); // The world's handle left
			});
		_world->Update();
		EXPECT_EQ(calls, 1);
		EXPECT_FALSE(loaded.IsConnected());
		EXPECT_TRUE(_world->GetScenes().Empty());
		EXPECT_FALSE(second.IsLoaded());
		EXPECT_FALSE(second.IsLoading());
		EXPECT_TRUE(third.IsLoading());

		ASSERT_TRUE(UpdateUntil([&third]() { return third.IsLoaded(); }));
		ASSERT_EQ(_world->GetScenes().Size(), 1u);
		EXPECT_EQ(_world->GetScenes()[0], third.GetScene());
		EXPECT_EQ(calls, 1);
	}

	// The application's start (Application::InitWorld): the scene of its StartupSettings, read from their file without loading it, loaded by its world
	TEST_F(SceneLoadTest, StartupScene)
	{
		/// @brief Where the settings are saved, gone with the manager at the end
		struct SettingsDirectory
		{
			~SettingsDirectory()
			{
				ProjectSettingsManager::DestroyInstance();
				FileSystem::GetInstance()->RemoveAll(_path);
			}

			Path _path = FileSystem::GetTemporaryPath() / ("HodStartupSettings_" + UID::GenerateUID().ToString());
		};

		SoftResourceRef<SceneResource> scene = CookScene({CookResource()});
		SettingsDirectory              directory;
		{
			ProjectSettingsManager::CreateInstance()->Load(directory._path); // No file yet
			StartupSettings* settings = ProjectSettingsManager::GetInstance()->Register<StartupSettings>();
			EXPECT_FALSE(settings->_scene.GetUid().IsValid());
			settings->_scene.SetUid(scene.GetUid()); // As the editor
			EXPECT_TRUE(ProjectSettingsManager::GetInstance()->Save(*settings));
			ProjectSettingsManager::DestroyInstance();
		}

		// As the application: the settings loaded, then registered by Game's runtime module (read from their file then)
		ProjectSettingsManager::CreateInstance()->Load(directory._path);
		ProjectSettingsManager::GetInstance()->Register<StartupSettings>();
		const StartupSettings* settings = StartupSettings::Get();
		ASSERT_NE(settings, nullptr);
		EXPECT_EQ(settings->_scene.GetUid(), scene.GetUid());
		EXPECT_FALSE(settings->_scene.IsLoaded());
		EXPECT_FALSE(settings->_scene.IsLoading());
		EXPECT_EQ(PreloadedComponent::_aliveCount, 0); // Not read

		_world->Play(); // Before its scene, as InitWorld
		SceneLoad load = _world->LoadScene(settings->_scene);
		ASSERT_TRUE(UpdateUntil([&load]() { return load.IsLoaded(); }));
		EXPECT_EQ(PreloadedComponent::_awakeCount, 1);
		EXPECT_EQ(PreloadedComponent::_updateCount, 1);
		EXPECT_FALSE(settings->_scene.IsLoaded()); // Its resource not kept by the settings for the whole game
	}
}
