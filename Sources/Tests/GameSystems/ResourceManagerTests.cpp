#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/Reflection/ReflectionDescriptor.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/GameSystems/Resource/Resource.hpp>
#include <HodEngine/GameSystems/Resource/ResourceContainer.hpp>
#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>
#include <HodEngine/GameSystems/Resource/ResourceVariant.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace hod
{
	/// @brief Counts its loads and deletions
	class TestResource : public Resource
	{
		REFLECTED_CLASS(TestResource, Resource)

	public:
		~TestResource() override
		{
			++_deletedCount;
			if (Thread::GetCurrentThreadId() != _mainThread)
			{
				++_deletedByAnotherThreadCount;
			}
		}

		bool Initialize(const ResourceContainer& /*resourceContainer*/) override
		{
			++_loadedCount;
			const std::function<void(TestResource&)> onInitialize = _onInitialize; // It may reset it
			if (onInitialize != nullptr)
			{
				onInitialize(*this);
			}
			return true;
		}

		ResourceHandle<TestResource> _reference;

		static inline std::atomic<int>                       _loadedCount = 0;
		static inline std::atomic<int>                       _deletedCount = 0;
		static inline std::atomic<int>                       _deletedByAnotherThreadCount = 0;
		static inline Thread::Id                             _mainThread = Thread::InvalidId;
		static inline std::function<void(TestResource& self)> _onInitialize = nullptr;
	};

	DESCRIBE_REFLECTED_CLASS(TestResource) {}

	/// @brief Test resources cooked in a directory of their own, loaded by a ResourceManager of the test's thread, the frames made (see
	/// ResourceManager::StartDeferringDeletions)
	class ResourceManagerTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			_ownsFileSystem = FileSystem::GetInstance() == nullptr;
			if (_ownsFileSystem)
			{
				ASSERT_TRUE(FileSystem::CreateInstance()->Init());
			}
			_directory = FileSystem::GetTemporaryPath() / "HodResourceManagerTests";
			std::filesystem::remove_all(_directory.GetString().CStr());
			ASSERT_TRUE(FileSystem::GetInstance()->CreateDirectories(_directory / ResourceVariant::UnlocalizedName));

			TestResource::_loadedCount = 0;
			TestResource::_deletedCount = 0;
			TestResource::_deletedByAnotherThreadCount = 0;
			TestResource::_mainThread = Thread::GetCurrentThreadId();
			TestResource::_onInitialize = nullptr;

			ResourceManager::CreateInstance()->SetResourceDirectory(_directory);
			ResourceManager::GetInstance()->StartDeferringDeletions();
		}

		void TearDown() override
		{
			if (ResourceManager::GetInstance() != nullptr)
			{
				ResourceManager::DestroyInstance();
			}
			TestResource::_onInitialize = nullptr;
			std::filesystem::remove_all(_directory.GetString().CStr());
			if (_ownsFileSystem)
			{
				FileSystem::DestroyInstance();
			}
		}

		/// @param assetContentHash What its header says it was cooked from
		void Cook(const UID& uid, uint64_t assetContentHash = 0)
		{
			ResourceContainer container;
			container.SetAssetContentHash(assetContentHash);
			EXPECT_TRUE(container.Save(_directory / ResourceVariant::UnlocalizedName / (uid.ToString() + ".res"), _directory));
		}

		UID Cook()
		{
			UID uid = UID::GenerateUID();
			Cook(uid);
			return uid;
		}

		static ResourceHandle<TestResource> Load(const UID& uid) { return ResourceManager::GetInstance()->GetResource<TestResource>(uid); }

		static void EndFrames(uint32_t count)
		{
			for (uint32_t frame = 0; frame < count; ++frame)
			{
				ResourceManager::GetInstance()->EndFrame();
			}
		}

		Path _directory;
		bool _ownsFileSystem = false;
	};

	TEST_F(ResourceManagerTest, LoadedOnce)
	{
		const UID                    uid = Cook();
		ResourceHandle<TestResource> resource = Load(uid);
		ASSERT_NE(resource, nullptr);
		EXPECT_EQ(Load(uid), resource);
		EXPECT_EQ(TestResource::_loadedCount, 1);
	}

	// Copied, moved, as a type it derives from, assigned to itself: released with its last handle
	TEST_F(ResourceManagerTest, ReleasedWithItsLastHandle)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(0);
		ResourceHandle<TestResource> resource = Load(Cook());
		ASSERT_NE(resource, nullptr);
		ResourceHandle<TestResource> copy = resource;
		ResourceHandle<Resource>     base = copy;
		ResourceHandle<TestResource> moved = std::move(copy);
		EXPECT_EQ(copy, nullptr);
		EXPECT_FALSE(copy);
		EXPECT_EQ(moved, resource);
		EXPECT_EQ(base.Get(), resource.Get());
		EXPECT_TRUE(base);

		resource.Reset();
		moved = nullptr;
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 0); // base references it

		ResourceHandle<TestResource> typed = ResourceHandle<TestResource>::StaticCast(base);
		base.Reset();
		ResourceHandle<TestResource>& same = typed;
		typed = same;
		typed = std::move(same);
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 0);
		ASSERT_NE(typed, nullptr);
		EXPECT_EQ(typed->GetUid(), (*typed).GetUid());

		typed.Reset();
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 1);
	}

	// Kept to the end of the frame it is released in, then for the delay
	TEST_F(ResourceManagerTest, DeletedOnceItsDelayIsOver)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(2);
		ResourceHandle<TestResource> resource = Load(Cook());
		ASSERT_NE(resource, nullptr);
		resource.Reset();
		EXPECT_EQ(TestResource::_deletedCount, 0);

		EndFrames(2);
		EXPECT_EQ(TestResource::_deletedCount, 0);
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 1);
	}

	// What the frame recorded may point to what it owns: never deleted before its end, whatever the delay
	TEST_F(ResourceManagerTest, DeletedAtTheEndOfItsFrameWithoutDelay)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(0);
		ResourceHandle<TestResource> resource = Load(Cook());
		ASSERT_NE(resource, nullptr);
		resource.Reset();
		EXPECT_EQ(TestResource::_deletedCount, 0);
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 1);
	}

	// Wanted again before it is deleted: taken back as it is, not read again; released again, its delay starts over
	TEST_F(ResourceManagerTest, TakenBackBeforeItIsDeleted)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(1);
		const UID                    uid = Cook();
		ResourceHandle<TestResource> resource = Load(uid);
		ASSERT_NE(resource, nullptr);
		const TestResource* released = resource.Get();
		resource.Reset();
		EndFrames(1);

		resource = Load(uid);
		EXPECT_EQ(resource.Get(), released);
		EXPECT_EQ(TestResource::_loadedCount, 1);

		EndFrames(3);
		EXPECT_EQ(TestResource::_deletedCount, 0); // Referenced

		resource.Reset();
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 0);
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 1);

		resource = Load(uid); // Deleted: read again
		EXPECT_NE(resource, nullptr);
		EXPECT_EQ(TestResource::_loadedCount, 2);
	}

	// Never deleted by the thread releasing it (a world's update, the audio's callback...)
	TEST_F(ResourceManagerTest, DeletedOnTheThreadOfTheManager)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(0);
		ResourceHandle<TestResource> resource = Load(Cook());
		ASSERT_NE(resource, nullptr);
		std::thread([&resource]() { resource.Reset(); }).join();
		EXPECT_EQ(TestResource::_deletedCount, 0);

		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 1);
		EXPECT_EQ(TestResource::_deletedByAnotherThreadCount, 0);
	}

	// Wanted by several threads at once: loaded once, by the first one, the others waiting for it
	TEST_F(ResourceManagerTest, LoadedOnceForSeveralThreads)
	{
		TestResource::_onInitialize = [](TestResource&) { std::this_thread::sleep_for(std::chrono::milliseconds(50)); };
		const UID uid = Cook();

		constexpr uint32_t                        threadCount = 8;
		std::vector<ResourceHandle<TestResource>> resources(threadCount);
		std::vector<std::thread>                  threads;
		for (uint32_t index = 0; index < threadCount; ++index)
		{
			threads.emplace_back([&resources, index, uid]() { resources[index] = Load(uid); });
		}
		for (std::thread& thread : threads)
		{
			thread.join();
		}

		EXPECT_EQ(TestResource::_loadedCount, 1);
		ASSERT_NE(resources[0], nullptr);
		for (const ResourceHandle<TestResource>& resource : resources)
		{
			EXPECT_EQ(resource, resources[0]);
		}
	}

	// Taken, copied and released by several threads while the frames go: each one loaded deleted once, none while a handle references it
	TEST_F(ResourceManagerTest, TakenAndReleasedBySeveralThreads)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(0);
		const UID uids[] = {Cook(), Cook(), Cook()};

		std::atomic<bool>            stop = false;
		std::atomic<int>             failedCount = 0;
		std::mutex                   passedMutex;
		ResourceHandle<TestResource> passed; // From one thread to another: copied while the one passing it lets go of its own
		std::vector<std::thread>     threads;
		for (uint32_t threadIndex = 0; threadIndex < 6; ++threadIndex)
		{
			threads.emplace_back(
				[&, threadIndex]()
				{
					for (uint32_t iteration = 0; stop == false; ++iteration)
					{
						ResourceHandle<TestResource> resource = Load(uids[(threadIndex + iteration) % 3]);
						if (resource == nullptr || resource->GetUid() != uids[(threadIndex + iteration) % 3])
						{
							++failedCount;
						}

						ResourceHandle<TestResource> received;
						{
							std::lock_guard lock(passedMutex);
							received = passed;
							passed = resource;
						}
						resource.Reset();
						if (received != nullptr && received->GetUid() != uids[0] && received->GetUid() != uids[1] && received->GetUid() != uids[2])
						{
							++failedCount;
						}
					}
				});
		}
		const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(300);
		while (std::chrono::steady_clock::now() < end)
		{
			ResourceManager::GetInstance()->EndFrame();
		}
		stop = true;
		for (std::thread& thread : threads)
		{
			thread.join();
		}
		passed.Reset();

		ResourceManager::GetInstance()->DestroyReleasedResources();
		EXPECT_EQ(failedCount, 0);
		EXPECT_GE(TestResource::_loadedCount, 3);
		EXPECT_EQ(TestResource::_deletedCount, TestResource::_loadedCount);
		EXPECT_EQ(TestResource::_deletedByAnotherThreadCount, 0);
	}

	// Wanted by its own loading (resources referencing each other): refused, nothing waits for itself
	TEST_F(ResourceManagerTest, WantedByItsOwnLoading)
	{
		bool                         reentered = false;
		ResourceHandle<TestResource> reenteredResource;
		TestResource::_onInitialize = [&](TestResource& self)
		{
			TestResource::_onInitialize = nullptr;
			reentered = true;
			reenteredResource = Load(self.GetUid());
		};
		ResourceHandle<TestResource> resource = Load(Cook());
		EXPECT_NE(resource, nullptr);
		EXPECT_TRUE(reentered);
		EXPECT_EQ(reenteredResource, nullptr);
	}

	// Not found: nullptr, nothing kept, read once it is there
	TEST_F(ResourceManagerTest, FailedThenFound)
	{
		const UID uid = UID::GenerateUID();
		EXPECT_EQ(Load(uid), nullptr);
		Cook(uid);
		EXPECT_NE(Load(uid), nullptr);
	}

	// Released then reloaded (its file changed, an editor tab closed without saving): dropped, read again when wanted, deleted at the end of the
	// frame on the thread of the manager
	TEST_F(ResourceManagerTest, ReloadedOnceReleased)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(10);
		const UID                    uid = Cook();
		ResourceHandle<TestResource> resource = Load(uid);
		ASSERT_NE(resource, nullptr);
		const TestResource* first = resource.Get();
		resource.Reset();

		std::thread([uid]() { ResourceManager::GetInstance()->Reload(uid); }).join(); // From any thread (the editor's file watching)
		resource = Load(uid);
		ASSERT_NE(resource, nullptr);
		EXPECT_NE(resource.Get(), first);
		EXPECT_EQ(TestResource::_loadedCount, 2);
		EXPECT_EQ(TestResource::_deletedCount, 0);
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 1);
		EXPECT_EQ(TestResource::_deletedByAnotherThreadCount, 0);

		ResourceManager::GetInstance()->Reload(UID::GenerateUID()); // Not loaded: nothing to do
	}

	// Reloaded while referenced: kept as it is for those referencing it, never taken back once released
	TEST_F(ResourceManagerTest, ReloadedWhileReferenced)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(10);
		const UID                    uid = Cook();
		ResourceHandle<TestResource> resource = Load(uid);
		ASSERT_NE(resource, nullptr);
		const TestResource* first = resource.Get();

		ResourceManager::GetInstance()->Reload(uid);
		EXPECT_EQ(Load(uid).Get(), first);
		EndFrames(2);
		EXPECT_EQ(TestResource::_deletedCount, 0);

		resource.Reset();
		resource = Load(uid);
		ASSERT_NE(resource, nullptr);
		EXPECT_NE(resource.Get(), first);
		EXPECT_EQ(TestResource::_loadedCount, 2);
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 1);

		resource.Reset(); // The new one, up to date: kept for its delay
		EndFrames(1);
		EXPECT_EQ(TestResource::_deletedCount, 1);
	}

	// Reloaded while it is loaded (it may read the previous file): outdated once loaded
	TEST_F(ResourceManagerTest, ReloadedWhileLoaded)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(10);
		const UID uid = Cook();
		TestResource::_onInitialize = [uid](TestResource&)
		{
			TestResource::_onInitialize = nullptr;
			std::thread([uid]() { ResourceManager::GetInstance()->Reload(uid); }).join();
		};
		ResourceHandle<TestResource> resource = Load(uid);
		ASSERT_NE(resource, nullptr);
		const TestResource* first = resource.Get();

		resource.Reset();
		resource = Load(uid);
		EXPECT_NE(resource.Get(), first);
		EXPECT_EQ(TestResource::_loadedCount, 2);
	}

	// At once, whatever the delay, with what only they referenced (a level left, a module unloaded)
	TEST_F(ResourceManagerTest, DestroyedAtOnceWithTheirReferences)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(100);
		ResourceHandle<TestResource> resource = Load(Cook());
		ASSERT_NE(resource, nullptr);
		resource->_reference = Load(Cook());
		ASSERT_NE(resource->_reference, nullptr);
		resource.Reset();

		ResourceManager::GetInstance()->DestroyReleasedResources();
		EXPECT_EQ(TestResource::_deletedCount, 2);
	}

	// Out of the frames (starting up, shutting down): deleted at once on the thread of the manager, each step freeing what it releases while what it
	// needs is there; by another thread, it waits for the manager
	TEST_F(ResourceManagerTest, DeletedAtOnceOutOfTheFrames)
	{
		ResourceManager::GetInstance()->SetReleaseDelay(10);
		ResourceHandle<TestResource> releasedInAFrame = Load(Cook());
		ASSERT_NE(releasedInAFrame, nullptr);
		releasedInAFrame.Reset();
		EXPECT_EQ(TestResource::_deletedCount, 0);

		ResourceManager::GetInstance()->StopDeferringDeletions(); // The frames are over: what waits is deleted
		EXPECT_EQ(TestResource::_deletedCount, 1);

		ResourceHandle<TestResource> resource = Load(Cook());
		ASSERT_NE(resource, nullptr);
		resource->_reference = Load(Cook());
		resource.Reset();
		EXPECT_EQ(TestResource::_deletedCount, 3); // With what only it referenced

		resource = Load(Cook());
		ASSERT_NE(resource, nullptr);
		std::thread([&resource]() { resource.Reset(); }).join();
		EXPECT_EQ(TestResource::_deletedCount, 3);
		ResourceManager::GetInstance()->DestroyReleasedResources();
		EXPECT_EQ(TestResource::_deletedCount, 4);
		EXPECT_EQ(TestResource::_deletedByAnotherThreadCount, 0);
	}

	// The released ones deleted with it, one outliving it deleted once released
	TEST_F(ResourceManagerTest, ManagerDestroyed)
	{
		ResourceHandle<TestResource> released = Load(Cook());
		ResourceHandle<TestResource> outliving = Load(Cook());
		ASSERT_NE(released, nullptr);
		ASSERT_NE(outliving, nullptr);
		released.Reset();

		ResourceManager::DestroyInstance();
		EXPECT_EQ(TestResource::_deletedCount, 1);
		outliving.Reset();
		EXPECT_EQ(TestResource::_deletedCount, 2);
	}
}
