#include <gtest/gtest.h>

#include "BlockedLoadingThreads.hpp"
#include "CookedResources.hpp"

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/Stream/MemoryStream.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>
#include <HodEngine/Game/Component.hpp>
#include <HodEngine/Game/ComponentFactory.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/ScenePreload.hpp>
#include <HodEngine/Game/SceneResource.hpp>
#include <HodEngine/Game/World.hpp>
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

		ResourceRef<PreloadedResource>     _mandatory;
		SoftResourceRef<PreloadedResource> _soft;
		bool                               _loadedWhenConstructed = false;

		static inline std::atomic<int>        _aliveCount = 0;
		static inline std::atomic<int>        _constructedCount = 0;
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
		SoftResourceRef<SceneResource> scene = CookGatedScene(4, 3, started, gate); // The last one: the others loaded meanwhile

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
		entityNode.AddChild("_localId").SetUInt64(1);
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
}
