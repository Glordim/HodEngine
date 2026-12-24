#include <gtest/gtest.h>

#include <Tests/Game/BlockedLoadingThreads.hpp>
#include <Tests/Game/CookedResources.hpp>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/GameSystems/Resource/Resource.hpp>
#include <HodEngine/GameSystems/Resource/ResourceLoadProgress.hpp>
#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>

#include <atomic>
#include <barrier>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace hod::background_loading_tests
{
	/// @brief What is loaded, where, in which order
	class LoadedResource : public Resource
	{
		REFLECTED_CLASS(LoadedResource, Resource)

	public:
		LoadedResource()
		{
			++_createdCount;
		}

		~LoadedResource() override
		{
			++_deletedCount;
			if (Thread::GetCurrentThreadId() != _mainThread)
			{
				++_deletedByAnotherThreadCount;
			}
		}

		bool Initialize(const ResourceContainer& /*resourceContainer*/) override
		{
			_loadingThread = Thread::GetCurrentThreadId();
			{
				std::scoped_lock lock(_orderMutex);
				_order.PushBack(GetUid());
			}
			++_loadedCount;
			if (_onInitialize != nullptr)
			{
				_onInitialize(*this);
			}
			return true;
		}

		Thread::Id                          _loadingThread = Thread::InvalidId;
		ResourceRef<LoadedResource>         _reference;
		Vector<ResourceRef<LoadedResource>> _references;

		static inline std::atomic<int>                     _createdCount = 0;
		static inline std::atomic<int>                     _deletedCount = 0;
		static inline std::atomic<int>                     _deletedByAnotherThreadCount = 0;
		static inline std::atomic<int>                     _loadedCount = 0;
		static inline Thread::Id                           _mainThread = Thread::InvalidId;
		static inline std::mutex                           _orderMutex;
		static inline Vector<UID>                          _order;
		static inline std::function<void(LoadedResource&)> _onInitialize = nullptr;
	};

	DESCRIBE_REFLECTED_CLASS(LoadedResource)
	{
		HOD_PROPERTY(_reference);
		HOD_PROPERTY(_references);
	}

	/// @brief Passed once open, by any thread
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

	class BackgroundLoadingTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			LoadedResource::_createdCount = 0;
			LoadedResource::_deletedCount = 0;
			LoadedResource::_deletedByAnotherThreadCount = 0;
			LoadedResource::_loadedCount = 0;
			LoadedResource::_mainThread = Thread::GetCurrentThreadId();
			LoadedResource::_order.Clear();
			LoadedResource::_onInitialize = nullptr;
			ResourceManager::GetInstance()->SetReleaseDelay(0);
			ResourceManager::GetInstance()->StartDeferringDeletions();
		}

		void TearDown() override
		{
			if (ResourceManager::GetInstance() != nullptr)
			{
				ResourceManager::GetInstance()->StopDeferringDeletions();
			}
			LoadedResource::_onInitialize = nullptr;
			EXPECT_EQ(LoadedResource::_deletedCount, LoadedResource::_createdCount);
		}

		UID Cook()
		{
			ResourceContainer container;
			return _resources.Save(container);
		}

		SoftResourceRef<LoadedResource> CookSoft()
		{
			SoftResourceRef<LoadedResource> reference;
			reference.SetUid(Cook());
			return reference;
		}

		CookedResources _resources; // Before what references them
	};

	// The game goes on while it is loaded, by another thread, used once it is there
	TEST_F(BackgroundLoadingTest, Preloaded)
	{
		Gate gate;
		LoadedResource::_onInitialize = [&gate](LoadedResource&) { gate.Wait(); };
		SoftResourceRef<LoadedResource> reference = CookSoft();
		EXPECT_FALSE(reference.IsLoading());

		reference.Preload();
		EXPECT_TRUE(reference.IsLoading());
		EXPECT_FALSE(reference.IsLoaded());
		reference.Preload(); // Nothing more
		EXPECT_TRUE(reference.IsLoading());

		gate.Open();
		ASSERT_TRUE(RunFramesUntil([&]() { return reference.IsLoading() == false; }));
		ASSERT_TRUE(reference.IsLoaded());
		ASSERT_NE(reference.GetResource(), nullptr);
		EXPECT_NE(reference.GetResource()->_loadingThread, LoadedResource::_mainThread);
		EXPECT_EQ(LoadedResource::_loadedCount, 1);

		reference.Preload();
		EXPECT_TRUE(reference.IsLoaded());
		reference.Release();
		EXPECT_FALSE(reference.IsLoaded());
		EXPECT_TRUE(reference.GetUid().IsValid());
		ResourceManager::GetInstance()->EndFrame();
		ResourceManager::GetInstance()->WaitForDeletions(); // Deleted by a job
		EXPECT_EQ(LoadedResource::_deletedCount, 1);
	}

	// Used before it is there: it waits, not loaded twice
	TEST_F(BackgroundLoadingTest, UsedWhileLoading)
	{
		Gate started;
		Gate gate;
		LoadedResource::_onInitialize = [&](LoadedResource&)
		{
			started.Open();
			gate.Wait();
		};
		SoftResourceRef<LoadedResource> reference = CookSoft();
		reference.Preload();
		started.Wait();

		std::thread opener(
			[&gate]()
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(50));
				gate.Open();
			});
		EXPECT_NE(reference.GetResource(), nullptr);
		EXPECT_TRUE(reference.IsLoaded());
		EXPECT_EQ(LoadedResource::_loadedCount, 1);
		opener.join();
	}

	// The loading threads busy with something else: loaded by the one using it, at once
	TEST_F(BackgroundLoadingTest, UsedBeforeItsLoadingStarts)
	{
		BlockedLoadingThreads           blocked(_resources);
		SoftResourceRef<LoadedResource> reference = CookSoft();
		reference.Preload();
		EXPECT_TRUE(reference.IsLoading());

		ASSERT_NE(reference.GetResource(), nullptr);
		EXPECT_EQ(reference.GetResource()->_loadingThread, LoadedResource::_mainThread);
		EXPECT_EQ(LoadedResource::_loadedCount, 1);
	}

	// Not wanted anymore: never loaded, unless something else wants it
	TEST_F(BackgroundLoadingTest, ReleasedBeforeItsLoadingStarts)
	{
		SoftResourceRef<LoadedResource> canceled = CookSoft();
		SoftResourceRef<LoadedResource> kept = CookSoft();
		{
			BlockedLoadingThreads blocked(_resources);
			canceled.Preload();
			kept.Preload();
			SoftResourceRef<LoadedResource> copy = kept;
			EXPECT_TRUE(copy.IsLoading());

			canceled.Release();
			EXPECT_FALSE(canceled.IsLoading());
			EXPECT_FALSE(canceled.IsLoaded());
			kept.Release();
			kept = copy;
			ResourceManager::GetInstance()->EndFrame();
			ResourceManager::GetInstance()->WaitForDeletions(); // Deleted by a job
			EXPECT_EQ(LoadedResource::_deletedCount, 1);
		}
		ASSERT_TRUE(RunFramesUntil([&]() { return kept.IsLoading() == false; }));
		EXPECT_TRUE(kept.IsLoaded());
		EXPECT_EQ(LoadedResource::_loadedCount, 1);

		EXPECT_NE(canceled.GetResource(), nullptr); // Wanted again
	}

	// Its loading goes on, then it is released as any other: taken back if it is wanted again meanwhile
	TEST_F(BackgroundLoadingTest, ReleasedWhileLoading)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(1000000);
		Gate started;
		Gate gate;
		LoadedResource::_onInitialize = [&](LoadedResource&)
		{
			started.Open();
			gate.Wait();
		};
		SoftResourceRef<LoadedResource> reference = CookSoft();
		reference.Preload();
		started.Wait();
		reference.Release();
		EXPECT_FALSE(reference.IsLoading());
		gate.Open();
		ResourceManager::GetInstance()->CancelLoads(); // Waits for it

		EXPECT_EQ(LoadedResource::_deletedCount, 0);
		EXPECT_NE(reference.GetResource(), nullptr);
		EXPECT_EQ(LoadedResource::_loadedCount, 1);

		reference.Release();
		ResourceManager::GetInstance()->DestroyReleasedResources();
		EXPECT_EQ(LoadedResource::_deletedCount, 1);
	}

	// Told by what polls it, tried again when used
	TEST_F(BackgroundLoadingTest, Failed)
	{
		const UID                       uid = UID::GenerateUID();
		SoftResourceRef<LoadedResource> reference;
		reference.SetUid(uid);
		reference.Preload();
		ASSERT_TRUE(RunFramesUntil([&]() { return reference.IsLoading() == false; }));
		EXPECT_FALSE(reference.IsLoaded());
		EXPECT_EQ(reference.GetResource(), nullptr);

		ResourceContainer container;
		_resources.Save(container, uid);
		EXPECT_NE(reference.GetResource(), nullptr);

		SoftResourceRef<LoadedResource> unset;
		unset.Preload();
		EXPECT_FALSE(unset.IsLoading()); // Nothing to wait for
		EXPECT_FALSE(unset.IsLoaded());
	}

	// What is loading is waited for, what isn't started is canceled: loaded when used
	TEST_F(BackgroundLoadingTest, Canceled)
	{
		SoftResourceRef<LoadedResource> loading = CookSoft();
		SoftResourceRef<LoadedResource> queued = CookSoft();
		Gate                            started;
		Gate                            gate;
		LoadedResource::_onInitialize = [&](LoadedResource& resource)
		{
			if (resource.GetUid() == loading.GetUid())
			{
				started.Open();
				gate.Wait();
			}
		};
		loading.Preload();
		started.Wait();
		std::thread opener;
		{
			BlockedLoadingThreads blocked(_resources, 1);
			queued.Preload();
			opener = std::thread(
				[&]()
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(50));
					gate.Open();
					blocked.Open(BackgroundScheduler::GetInstance()->GetThreadCount());
				});
			ResourceManager::GetInstance()->CancelLoads();
			EXPECT_TRUE(loading.IsLoaded()); // Nothing loading anymore
			opener.join();
		}
		EXPECT_FALSE(queued.IsLoading());
		EXPECT_FALSE(queued.IsLoaded());
		EXPECT_EQ(LoadedResource::_loadedCount, 1);

		EXPECT_NE(queued.GetResource(), nullptr);
		queued.Release();
		queued.Preload(); // The loading threads still there
		EXPECT_TRUE(RunFramesUntil([&]() { return queued.IsLoaded(); }));
	}

	// What is needed (something waits for it, or is about to) isn't canceled: loaded before CancelLoads returns, what is preloaded canceled
	TEST_F(BackgroundLoadingTest, CanceledButWhatIsNeeded)
	{
		const UID   needed = Cook();
		const UID   preloaded = Cook();
		std::thread opener;
		{
			BlockedLoadingThreads blocked(_resources);
			ResourceRequest       neededRequest = ResourceManager::GetInstance()->Request(LoadedResource::GetReflectionDescriptor(), needed, ResourceRequest::Priority::Needed);
			ResourceRequest preloadedRequest = ResourceManager::GetInstance()->Request(LoadedResource::GetReflectionDescriptor(), preloaded, ResourceRequest::Priority::Preloaded);
			opener = std::thread(
				[&blocked]()
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(50));
					blocked.Open(BackgroundScheduler::GetInstance()->GetThreadCount());
				});
			ResourceManager::GetInstance()->CancelLoads();
			EXPECT_TRUE(neededRequest.IsLoaded());
			EXPECT_TRUE(preloadedRequest.HasFailed());
			opener.join();
		}
		EXPECT_EQ(LoadedResource::_loadedCount, 1);
	}

	// What something waits for before what is for later, preloaded before or not; in each, the first one asked for first
	TEST_F(BackgroundLoadingTest, NeededBeforePreloaded)
	{
		const UID preloaded = Cook();
		const UID needed = Cook();
		const UID preloadedThenNeeded = Cook();
		const UID lastPreloaded = Cook();

		Vector<ResourceRequest> requests;
		auto                    request = [&requests](const UID& uid, ResourceRequest::Priority priority)
		{ requests.PushBack(ResourceManager::GetInstance()->Request(LoadedResource::GetReflectionDescriptor(), uid, priority)); };

		BlockedLoadingThreads blocked(_resources);
		request(preloaded, ResourceRequest::Priority::Preloaded);
		request(preloadedThenNeeded, ResourceRequest::Priority::Preloaded);
		request(lastPreloaded, ResourceRequest::Priority::Preloaded);
		request(needed, ResourceRequest::Priority::Needed);
		request(preloadedThenNeeded, ResourceRequest::Priority::Needed);
		blocked.Open(1); // One thread: one after the other
		ASSERT_TRUE(RunFramesUntil([]() { return LoadedResource::_loadedCount == 4; }));
		ASSERT_EQ(LoadedResource::_order.Size(), 4u);
		EXPECT_EQ(LoadedResource::_order[0], needed);
		EXPECT_EQ(LoadedResource::_order[1], preloadedThenNeeded);
		EXPECT_EQ(LoadedResource::_order[2], preloaded);
		EXPECT_EQ(LoadedResource::_order[3], lastPreloaded);
	}

	// Among the other jobs of the BackgroundScheduler (an import, a cook): what is needed before them, what is preloaded after them
	TEST_F(BackgroundLoadingTest, AmongTheOtherJobs)
	{
		class OtherJob : public BackgroundJob
		{
		public:
			const UID _uid = UID::GenerateUID();

		protected:
			void Execute() override
			{
				std::scoped_lock lock(LoadedResource::_orderMutex);
				LoadedResource::_order.PushBack(_uid);
			}
		};

		const UID preloaded = Cook();
		const UID needed = Cook();
		OtherJob  other;
		{
			Vector<ResourceRequest> requests;
			BlockedLoadingThreads   blocked(_resources);
			requests.PushBack(ResourceManager::GetInstance()->Request(LoadedResource::GetReflectionDescriptor(), preloaded, ResourceRequest::Priority::Preloaded));
			BackgroundScheduler::GetInstance()->Push(other, BackgroundJob::Priority::Normal);
			requests.PushBack(ResourceManager::GetInstance()->Request(LoadedResource::GetReflectionDescriptor(), needed, ResourceRequest::Priority::Needed));
			blocked.Open(1); // One thread: one after the other
			ASSERT_TRUE(RunFramesUntil([]() { return LoadedResource::_loadedCount == 2; }));
		}
		BackgroundScheduler::GetInstance()->Wait(other);
		ASSERT_EQ(LoadedResource::_order.Size(), 3u);
		EXPECT_EQ(LoadedResource::_order[0], needed);
		EXPECT_EQ(LoadedResource::_order[1], other._uid);
		EXPECT_EQ(LoadedResource::_order[2], preloaded);
	}

	// Asked for all at once: two of them loaded at the same time, at least
	TEST_F(BackgroundLoadingTest, MandatoryReferencesLoadedTogether)
	{
		const UID   parent = Cook();
		Vector<UID> uids;
		for (uint32_t index = 0; index < 4; ++index)
		{
			uids.PushBack(Cook());
		}

		std::mutex              mutex;
		std::condition_variable condition;
		uint32_t                startedCount = 0;
		bool                    together = true;
		LoadedResource::_onInitialize = [&](LoadedResource& resource)
		{
			if (resource.GetUid() == uids[0] || resource.GetUid() == uids[1])
			{
				std::unique_lock lock(mutex);
				++startedCount;
				condition.notify_all();
				together &= condition.wait_for(lock, std::chrono::seconds(10), [&]() { return startedCount == 2; });
			}
			else if (resource.GetUid() == parent)
			{
				for (const UID& uid : uids)
				{
					Document document;
					Serializer::Serialize(uid, document.GetRootNode().AddChild("_uid"));
					Serializer::Deserialize(resource._references.EmplaceBack(), document.GetRootNode()); // As read: not loaded by SetUid
				}
				ResourceRefBase::LoadMandatory(resource.GetReflectionDescriptorV(), &resource);
			}
		};

		SoftResourceRef<LoadedResource> reference;
		reference.SetUid(parent);
		reference.Preload();
		ASSERT_TRUE(RunFramesUntil([&]() { return reference.IsLoading() == false; }));
		ASSERT_TRUE(reference.IsLoaded());
		EXPECT_TRUE(together);
		EXPECT_EQ(LoadedResource::_loadedCount, 5);
		for (const ResourceRef<LoadedResource>& child : reference.GetResource()->_references)
		{
			EXPECT_TRUE(child.IsLoaded()); // Ready with what references it
		}
	}

	// Followed by another thread as they arrive, whatever the thread loading each one: one stuck, the others counted (a loading screen)
	TEST_F(BackgroundLoadingTest, MandatoryReferencesProgress)
	{
		Vector<ResourceRef<LoadedResource>> references;
		references.Resize(5); // The last one without a UID: nothing to load
		for (uint32_t index = 0; index < 4; ++index)
		{
			Document document;
			Serializer::Serialize(Cook(), document.GetRootNode().AddChild("_uid"));
			Serializer::Deserialize(references[index], document.GetRootNode()); // As read: not loaded by SetUid
		}
		Vector<const ResourceRefBase*> pointers;
		for (const ResourceRef<LoadedResource>& reference : references)
		{
			pointers.PushBack(&reference);
		}

		Gate      started;
		Gate      gate;
		const UID stuck = references[0].GetUid(); // Loaded by the thread loading them, unless a thread of the scheduler takes it first
		LoadedResource::_onInitialize = [&](LoadedResource& resource)
		{
			if (resource.GetUid() == stuck)
			{
				started.Open();
				gate.Wait();
			}
		};

		ResourceLoadProgress progress;
		EXPECT_FLOAT_EQ(progress.Get(), 0.0f); // Nothing asked for
		std::thread loader([&]() { ResourceRefBase::LoadMandatory(pointers, ResourceRequest::Priority::Preloaded, &progress); });
		started.Wait();
		EXPECT_TRUE(RunFramesUntil([&]() { return progress.Get() > 0.75f; })); // 4 of 5: the 3 others, and the one without a UID
		EXPECT_LT(progress.Get(), 1.0f);

		gate.Open();
		loader.join();
		EXPECT_FLOAT_EQ(progress.Get(), 1.0f);
		for (uint32_t index = 0; index < 4; ++index)
		{
			EXPECT_TRUE(references[index].IsLoaded());
		}

		references.Clear(); // Not kept by the progress once the loading is over
		ResourceManager::GetInstance()->EndFrame();
		ResourceManager::GetInstance()->WaitForDeletions();
		EXPECT_EQ(LoadedResource::_deletedCount, 4);
		progress.Reset();
		EXPECT_FLOAT_EQ(progress.Get(), 0.0f);
	}

	// Resources wanting each other, each loaded by a thread of its own: none waits forever, the reference closing the cycle left out
	TEST_F(BackgroundLoadingTest, CycleLoadedBySeveralThreads)
	{
		for (uint32_t count : {2u, 3u})
		{
			Vector<UID> uids;
			for (uint32_t index = 0; index < count; ++index)
			{
				uids.PushBack(Cook());
			}

			std::barrier barrier(count);
			LoadedResource::_onInitialize = [&](LoadedResource& resource)
			{
				for (uint32_t index = 0; index < count; ++index)
				{
					if (resource.GetUid() == uids[index])
					{
						barrier.arrive_and_wait(); // All of them loading
						resource._reference.SetUid(uids[(index + 1) % count]);
					}
				}
			};

			std::vector<SoftResourceRef<LoadedResource>> references(count);
			std::vector<std::thread>                     threads;
			for (uint32_t index = 0; index < count; ++index)
			{
				references[index].SetUid(uids[index]);
				threads.emplace_back([&references, index]() { references[index].GetResource(); });
			}
			for (std::thread& thread : threads)
			{
				thread.join();
			}

			uint32_t leftOutCount = 0;
			for (const SoftResourceRef<LoadedResource>& reference : references)
			{
				ASSERT_TRUE(reference.IsLoaded());
				leftOutCount += reference.GetResource()->_reference.IsLoaded() ? 0 : 1;
			}
			EXPECT_EQ(leftOutCount, 1u);
		}
	}

	// Its file changed before it is read: read as it is now, not outdated
	TEST_F(BackgroundLoadingTest, ReloadedBeforeItsLoadingStarts)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(10);
		BlockedLoadingThreads           blocked(_resources);
		SoftResourceRef<LoadedResource> reference = CookSoft();
		reference.Preload();
		ResourceManager::GetInstance()->Reload(reference.GetUid());
		ASSERT_NE(reference.GetResource(), nullptr);

		reference.Release();
		EXPECT_NE(reference.GetResource(), nullptr);
		EXPECT_EQ(LoadedResource::_loadedCount, 1); // Taken back
	}

	// What is loading ends first, what isn't started never does; those outliving it are deleted with their last reference
	TEST_F(BackgroundLoadingTest, ManagerDestroyedWhileLoading)
	{
		SoftResourceRef<LoadedResource>         loading = CookSoft();
		Vector<SoftResourceRef<LoadedResource>> queued;
		Gate                                    started;
		Gate                                    gate;
		LoadedResource::_onInitialize = [&](LoadedResource& resource)
		{
			if (resource.GetUid() == loading.GetUid())
			{
				started.Open();
				gate.Wait();
				resource._reference.SetUid(Cook()); // Loaded whole, what it needs too
			}
		};
		loading.Preload();
		started.Wait();
		std::thread opener;
		{
			BlockedLoadingThreads blocked(_resources, 1);
			for (uint32_t index = 0; index < 3; ++index)
			{
				queued.PushBack(CookSoft());
				queued.Back().Preload();
			}
			opener = std::thread(
				[&]()
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(50));
					gate.Open();
					blocked.Open(BackgroundScheduler::GetInstance()->GetThreadCount());
				});
			ResourceManager::DestroyInstance();
			opener.join();
		}
		EXPECT_EQ(LoadedResource::_loadedCount, 2);
		EXPECT_TRUE(loading.IsLoaded());
		for (const SoftResourceRef<LoadedResource>& reference : queued)
		{
			EXPECT_FALSE(reference.IsLoading());
			EXPECT_FALSE(reference.IsLoaded());
		}
	}

	// Destroyed while its jobs wait behind the scheduler's other jobs (imports, cooks): canceled, not waited for
	TEST_F(BackgroundLoadingTest, ManagerDestroyedWithItsJobsQueued)
	{
		class OtherJob : public BackgroundJob
		{
		public:
			OtherJob(Gate& gate, std::atomic<uint32_t>& startedCount)
			: _gate(gate)
			, _startedCount(startedCount)
			{
			}

		protected:
			void Execute() override
			{
				++_startedCount;
				_gate.Wait();
			}

		private:
			Gate&                  _gate;
			std::atomic<uint32_t>& _startedCount;
		};

		const uint32_t         threadCount = BackgroundScheduler::GetInstance()->GetThreadCount();
		Gate                   gate;
		std::atomic<uint32_t>  startedCount = 0;
		std::vector<OtherJob*> others;
		for (uint32_t index = 0; index < threadCount; ++index)
		{
			others.push_back(DefaultAllocator::GetInstance().New<OtherJob>(gate, startedCount));
			BackgroundScheduler::GetInstance()->Push(*others.back(), BackgroundJob::Priority::Normal);
		}
		ASSERT_TRUE(RunFramesUntil([&]() { return startedCount == threadCount; })); // All the threads taken

		Vector<SoftResourceRef<LoadedResource>> queued;
		for (uint32_t index = 0; index < 3; ++index)
		{
			queued.PushBack(CookSoft());
			queued.Back().Preload();
		}

		std::atomic<bool> opened = false;
		std::thread       opener(
			[&]()
			{
				std::this_thread::sleep_for(std::chrono::seconds(2)); // Long after the manager is gone, unless it waits for its jobs
				opened = true;
				gate.Open();
			});
		ResourceManager::DestroyInstance();
		EXPECT_FALSE(opened); // Its jobs canceled: not waited for behind the others
		opener.join();

		for (OtherJob* other : others)
		{
			BackgroundScheduler::GetInstance()->Wait(*other);
			DefaultAllocator::GetInstance().Delete(other);
		}
		EXPECT_EQ(LoadedResource::_loadedCount, 0);
		for (const SoftResourceRef<LoadedResource>& reference : queued)
		{
			EXPECT_FALSE(reference.IsLoading());
			EXPECT_FALSE(reference.IsLoaded());
		}
	}

	// Preloaded, used, let go of by several threads while the frames go, each with what it references: loaded once at a time, deleted once, none left
	TEST_F(BackgroundLoadingTest, BySeveralThreadsAtOnce)
	{
		Vector<UID> parents;
		Vector<UID> children;
		for (uint32_t index = 0; index < 6; ++index)
		{
			parents.PushBack(Cook());
			children.PushBack(Cook());
		}
		LoadedResource::_onInitialize = [&](LoadedResource& resource)
		{
			for (uint32_t index = 0; index < parents.Size(); ++index)
			{
				if (resource.GetUid() == parents[index])
				{
					resource._reference.SetUid(children[index]);
					resource._references.EmplaceBack().SetUid(children[(index + 1) % children.Size()]);
				}
			}
		};

		std::atomic<bool>        stop = false;
		std::atomic<int>         failedCount = 0;
		std::vector<std::thread> threads;
		for (uint32_t threadIndex = 0; threadIndex < 4; ++threadIndex)
		{
			threads.emplace_back(
				[&, threadIndex]()
				{
					for (uint32_t iteration = threadIndex; stop == false; ++iteration)
					{
						SoftResourceRef<LoadedResource> reference;
						reference.SetUid(parents[iteration % parents.Size()]);
						reference.Preload();
						if (iteration % 3 == 0)
						{
							reference.Release();
						}
						else if (iteration % 3 == 1)
						{
							while (reference.IsLoading())
							{
								std::this_thread::yield();
							}
							failedCount += reference.IsLoaded() ? 0 : 1;
						}
						if (iteration % 2 == 0)
						{
							ResourceHandle<LoadedResource> resource = reference.GetResource();
							failedCount += (resource != nullptr && resource->_reference.IsLoaded() && resource->_references[0].IsLoaded()) ? 0 : 1;
						}
					}
				});
		}
		const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
		while (std::chrono::steady_clock::now() < end)
		{
			ResourceManager::GetInstance()->EndFrame();
		}
		stop = true;
		for (std::thread& thread : threads)
		{
			thread.join();
		}
		EXPECT_EQ(failedCount, 0);
		EXPECT_GT(LoadedResource::_loadedCount, 12);
		// All deleted: see TearDown
	}
	// While the frames are made: deleted by a job of the BackgroundScheduler, the frame not waiting for it
	TEST_F(BackgroundLoadingTest, DeletedInTheBackground)
	{
		SoftResourceRef<LoadedResource> reference = CookSoft();
		ASSERT_NE(reference.GetResource(), nullptr);
		reference.Release();
		ResourceManager::GetInstance()->EndFrame();

		const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
		while (LoadedResource::_deletedCount == 0 && std::chrono::steady_clock::now() < end)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		EXPECT_EQ(LoadedResource::_deletedCount, 1);
		EXPECT_EQ(LoadedResource::_deletedByAnotherThreadCount, 1);
	}

	// Before a module goes (its code may be needed): what was given to the jobs is deleted, a job not started run by this thread
	TEST_F(BackgroundLoadingTest, DeletionsWaitedFor)
	{
		SoftResourceRef<LoadedResource> reference = CookSoft();
		ASSERT_NE(reference.GetResource(), nullptr);
		BlockedLoadingThreads blocked(_resources);
		reference.Release();
		ResourceManager::GetInstance()->EndFrame(); // Its job queued: the threads are busy
		EXPECT_EQ(LoadedResource::_deletedCount, 0);

		ResourceManager::GetInstance()->DestroyReleasedResources();
		EXPECT_EQ(LoadedResource::_deletedCount, 1);
		EXPECT_EQ(LoadedResource::_deletedByAnotherThreadCount, 0); // By this thread
	}

	// Wanted again while its deletion waits: read again, another one, the previous one deleted all the same
	TEST_F(BackgroundLoadingTest, WantedAgainWhileDeleted)
	{
		SoftResourceRef<LoadedResource> reference = CookSoft();
		ASSERT_NE(reference.GetResource(), nullptr);
		BlockedLoadingThreads blocked(_resources);
		reference.Release();
		ResourceManager::GetInstance()->EndFrame(); // Its job queued: the threads are busy

		ResourceHandle<LoadedResource> again = reference.GetResource(); // Loaded by this thread
		ASSERT_NE(again, nullptr);
		EXPECT_EQ(LoadedResource::_loadedCount, 2);
		EXPECT_EQ(LoadedResource::_deletedCount, 0);

		ResourceManager::GetInstance()->WaitForDeletions();
		EXPECT_EQ(LoadedResource::_deletedCount, 1);
		EXPECT_EQ(LoadedResource::_createdCount, 2);
		EXPECT_EQ(reference.GetResource(), again);
	}

	// Released by a resource deleted in the background, as by any thread: deleted at a next frame
	TEST_F(BackgroundLoadingTest, ReleasedByAResourceDeletedInTheBackground)
	{
		SoftResourceRef<LoadedResource> referencing = CookSoft();
		{
			ResourceHandle<LoadedResource> resource = referencing.GetResource();
			ASSERT_NE(resource, nullptr);
			resource->_reference.SetUid(Cook()); // Loaded as soon as set
		}
		EXPECT_EQ(LoadedResource::_loadedCount, 2);

		referencing.Release();
		ASSERT_TRUE(RunFramesUntil([]() { return LoadedResource::_deletedCount == 2; }));
		EXPECT_EQ(LoadedResource::_deletedByAnotherThreadCount, 2);
	}
}
