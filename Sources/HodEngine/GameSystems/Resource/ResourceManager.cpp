#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"
#include "HodEngine/GameSystems/Resource/ResourceManager.hpp"

#include "HodEngine/GameSystems/Resource/ResourceContainer.hpp"

#include "HodEngine/Core/Assert.hpp"
#include "HodEngine/Core/Math.hpp"
#include "HodEngine/Core/Profiler.hpp"
#include "HodEngine/Core/SystemInfo.hpp"
#include "HodEngine/GameSystems/Resource/Resource.hpp"
#include "HodEngine/GameSystems/Resource/ResourceVariant.hpp"

#include "HodEngine/Core/Output/OutputService.hpp"

#undef FindResource

namespace hod::inline gamesystems
{
	/// @brief The resources released deleted; those still referenced are deleted once released, at once (see Release)
	ResourceManager::~ResourceManager()
	{
		StopLoadingThreads();
		DestroyReleasedResources();
	}

	/// @brief
	/// @param directory
	void ResourceManager::SetResourceDirectory(const Path& directory)
	{
#if defined(ANDROID)
		_directory = "";
#else
		_directory = directory;
#endif
	}

	/// @brief
	/// @param frames
	void ResourceManager::SetReleaseDelay(uint32_t frames)
	{
		std::scoped_lock lock(_mutex);
		_releaseDelay = frames;
	}

	/// @brief
	/// @return
	uint32_t ResourceManager::GetReleaseDelay() const
	{
		std::scoped_lock lock(_mutex);
		return _releaseDelay;
	}

	/// @brief
	/// @param uid
	/// @return
	Path ResourceManager::GetPath(const UID& uid) const
	{
		return _directory / ResourceVariant::UnlocalizedName / (uid.ToString() + ".res");
	}

	/// @brief
	/// @param resource
	/// @param uid
	/// @return
	bool ResourceManager::ReadAndInitialize(Resource& resource, const UID& uid) const
	{
		PROFILER_SCOPED_EVENT("ResourceManager::Load");

		const Path path = GetPath(uid);
		if (_fileNotFoundCallback != nullptr && FileSystem::GetInstance()->Exists(path) == false && _fileNotFoundCallback(uid) == false)
		{
			return false;
		}

		ResourceContainer resourceContainer;
		if (resourceContainer.LoadHeader(path) == false)
		{
			return false;
		}
		if (_checkUpToDateCallback != nullptr && _checkUpToDateCallback(uid, resourceContainer) == false)
		{
			return false;
		}
		if (resourceContainer.Load(path) == false)
		{
			return false;
		}

		if (resource.Initialize(resourceContainer) == false)
		{
			OUTPUT_ERROR("ResourceManager::Load: resource {} initialize failed", uid.ToString());
			return false;
		}
		return true;
	}

	/// @brief
	/// @param reflectionDescriptor
	/// @param uid
	/// @return
	ResourceHandle<Resource> ResourceManager::GetResource(const ReflectionDescriptor& reflectionDescriptor, const UID& uid)
	{
		return Load(reflectionDescriptor, uid).Get();
	}

	/// @brief
	/// @param reflectionDescriptor
	/// @param uid
	/// @return
	ResourceRequest ResourceManager::Load(const ReflectionDescriptor& reflectionDescriptor, const UID& uid)
	{
		ResourceRequest  request; // Before the lock: let go of once it is released
		std::unique_lock lock(_mutex);
		Resource&        resource = FindOrCreate(reflectionDescriptor, uid);
		request._resource = MakeHandle(resource);
		if (Wait(resource, lock) || resource._state == Resource::State::Failed)
		{
			return request;
		}
		return ResourceRequest(); // Wanted by its own loading: not kept, they would keep each other
	}

	/// @brief
	/// @param reflectionDescriptor
	/// @param uid
	/// @param priority
	/// @return
	ResourceRequest ResourceManager::Request(const ReflectionDescriptor& reflectionDescriptor, const UID& uid, ResourceRequest::Priority priority)
	{
		ResourceRequest  request;
		std::scoped_lock lock(_mutex);
		Resource&        resource = FindOrCreate(reflectionDescriptor, uid);
		const bool       created = (resource._handleCount == 0 && resource._state == Resource::State::Queued);
		request._resource = MakeHandle(resource);
		if (created || (resource._state == Resource::State::Queued && priority == ResourceRequest::Priority::Needed)) // Preloaded, then needed: before the others
		{
			Dequeue(resource);
			Enqueue(resource, priority);
		}
		return request;
	}

	/// @brief
	/// @param reflectionDescriptor
	/// @param uid
	/// @return
	Resource& ResourceManager::FindOrCreate(const ReflectionDescriptor& reflectionDescriptor, const UID& uid)
	{
		auto it = _resources.find(uid);
		if (it != _resources.end())
		{
			Resource& found = *it->second;
			if (found._state == Resource::State::Released)
			{
				found._state = Resource::State::Loaded; // Taken back (one outdated isn't kept, see Reload)
			}
			return found;
		}

		Resource* resource = reflectionDescriptor.CreateInstance<Resource>(); // Built only, empty (see Resource)
		resource->_uid = uid;
		_resources.emplace(uid, resource);
		return *resource;
	}

	/// @brief
	/// @param resource
	/// @return
	bool ResourceManager::Wait(Resource& resource)
	{
		std::unique_lock lock(_mutex);
		return Wait(resource, lock);
	}

	/// @brief
	/// @param resource
	/// @param lock
	/// @return
	bool ResourceManager::Wait(Resource& resource, std::unique_lock<std::mutex>& lock)
	{
		if (resource._state == Resource::State::Queued)
		{
			Dequeue(resource);
			LoadOnThisThread(resource, lock);
		}
		else if (resource._state == Resource::State::Loading)
		{
			if (WouldWaitForever(resource))
			{
				OUTPUT_ERROR("ResourceManager: resource {} wanted by its own loading: resources referencing each other, one of these references has to be a SoftResourceRef",
				             resource._uid.ToString());
				return false;
			}

			const Thread::Id thisThread = Thread::GetCurrentThreadId();
			_waitingThreads.PushBack({thisThread, &resource});
			_loadedCondition.wait(lock, [&resource]() { return resource._state != Resource::State::Loading; });
			for (uint32_t index = 0; index < _waitingThreads.Size(); ++index)
			{
				if (_waitingThreads[index]._thread == thisThread)
				{
					_waitingThreads.Erase(index);
					break;
				}
			}
		}
		return resource._state == Resource::State::Loaded;
	}

	/// @brief From a resource being loaded to the one its thread waits for, and so on: back to this thread, each would wait for the other. What a thread
	/// is loading is always wanted by what it was loading before (nothing else is loaded while it loads), so it is a cycle of the resources themselves
	/// @param resource
	/// @return
	bool ResourceManager::WouldWaitForever(const Resource& resource) const
	{
		const Thread::Id thisThread = Thread::GetCurrentThreadId();
		const Resource*  wanted = &resource;
		while (wanted != nullptr && wanted->_state == Resource::State::Loading)
		{
			if (wanted->_loadingThread == thisThread)
			{
				return true;
			}

			const Resource* next = nullptr; // None: it isn't waiting, it loads
			for (const WaitingThread& waitingThread : _waitingThreads)
			{
				if (waitingThread._thread == wanted->_loadingThread)
				{
					next = waitingThread._resource;
					break;
				}
			}
			wanted = next;
		}
		return false;
	}

	/// @brief
	/// @param resource
	/// @param lock
	void ResourceManager::LoadOnThisThread(Resource& resource, std::unique_lock<std::mutex>& lock)
	{
		const UID uid = resource._uid;
		resource._state = Resource::State::Loading;
		resource._loadingThread = Thread::GetCurrentThreadId();
		++_loadingCount;

		lock.unlock();
		const bool loaded = ReadAndInitialize(resource, uid); // Nobody removes it meanwhile
		lock.lock();

		--_loadingCount;
		resource._loadingThread = Thread::InvalidId;
		if (loaded == false)
		{
			SetFailed(resource);
		}
		else
		{
			resource._state = Resource::State::Loaded; // Outdated already if Reload was called meanwhile: it may have read the previous file
			if (resource._handleCount == 0)            // Let go of meanwhile
			{
				SetReleased(resource);
			}
		}
		_loadedCondition.notify_all();
	}

	/// @brief
	/// @param resource
	void ResourceManager::SetFailed(Resource& resource)
	{
		_resources.erase(resource._uid);
		resource._state = Resource::State::Failed;
		if (resource._handleCount == 0)
		{
			_detachedResources.PushBack(&resource); // Deleted on the thread of the manager, as the others
		}
	}

	/// @brief
	/// @param resource
	/// @param priority
	void ResourceManager::Enqueue(Resource& resource, ResourceRequest::Priority priority)
	{
		if (priority == ResourceRequest::Priority::Needed)
		{
			_queue.Insert(_neededCount, &resource);
			++_neededCount;
		}
		else
		{
			_queue.PushBack(&resource);
		}
		StartLoadingThreads();
		_queueCondition.notify_one();
	}

	/// @brief
	/// @param resource
	void ResourceManager::Dequeue(const Resource& resource)
	{
		for (uint32_t index = 0; index < _queue.Size(); ++index)
		{
			if (_queue[index] == &resource)
			{
				_queue.Erase(index);
				if (index < _neededCount)
				{
					--_neededCount;
				}
				return;
			}
		}
	}

	/// @brief
	/// @return
	uint32_t ResourceManager::GetLoadingThreadCount()
	{
		return Clamp(SystemInfo::GetLogicalCoreCount() / 2, 1u, MaxLoadingThreadCount);
	}

	/// @brief
	void ResourceManager::StartLoadingThreads()
	{
		if (_loadingThreadCount != 0)
		{
			return;
		}
		_loadingThreadCount = GetLoadingThreadCount();
		for (uint32_t index = 0; index < _loadingThreadCount; ++index)
		{
			_loadingThreads[index].Start(&ResourceManager::RunLoadingThread, this, Thread::Priority::Low, "ResourceLoading");
		}
	}

	/// @brief
	void ResourceManager::StopLoadingThreads()
	{
		CancelLoads();
		{
			std::scoped_lock lock(_mutex);
			_stopLoadingThreads = true;
		}
		_queueCondition.notify_all();
		for (uint32_t index = 0; index < _loadingThreadCount; ++index)
		{
			_loadingThreads[index].Join();
		}
		_loadingThreadCount = 0;
	}

	/// @brief
	/// @param resourceManager
	/// @return
	int ResourceManager::RunLoadingThread(void* resourceManager)
	{
		ResourceManager& self = *static_cast<ResourceManager*>(resourceManager);
		std::unique_lock lock(self._mutex);
		while (true)
		{
			self._queueCondition.wait(lock, [&self]() { return self._stopLoadingThreads || self._queue.Empty() == false; });
			if (self._stopLoadingThreads)
			{
				return 0;
			}
			Resource& resource = *self._queue.Front();
			self.Dequeue(resource);
			self.LoadOnThisThread(resource, lock);
		}
	}

	/// @brief
	void ResourceManager::CancelLoads()
	{
		Assert(Thread::GetCurrentThreadId() == _threadId);

		std::unique_lock lock(_mutex);
		while (_queue.Size() > _neededCount)
		{
			Resource& resource = *_queue.Back();
			_queue.PopBack();
			SetFailed(resource);
		}
		// What is needed is left to what waits for it: what is being loaded is loaded whole
		_loadedCondition.wait(lock, [this]() { return _loadingCount == 0 && _queue.Empty(); });
	}

	/// @brief
	/// @param uid
	void ResourceManager::Reload(const UID& uid)
	{
		bool deleteAtOnce = false;
		{
			std::scoped_lock lock(_mutex);
			auto             it = _resources.find(uid);
			if (it == _resources.end())
			{
				return;
			}
			Resource& resource = *it->second;
			if (resource._state == Resource::State::Released) // No handle
			{
				_detachedResources.PushBack(&resource);
				_resources.erase(it);
				deleteAtOnce = DeletesAtOnce();
			}
			else if (resource._state != Resource::State::Queued) // Nothing read yet
			{
				resource._outdated = true;
			}
		}

		if (deleteAtOnce)
		{
			DestroyReleasedResources();
		}
	}

	/// @brief
	/// @param resource
	/// @return
	ResourceHandle<Resource> ResourceManager::MakeHandle(Resource& resource)
	{
		return ResourceHandle<Resource>::StaticCast(ResourceHandleBase(resource));
	}

	/// @brief Locked
	/// @return
	bool ResourceManager::DeletesAtOnce() const
	{
		return _deferringDeletions == false && Thread::GetCurrentThreadId() == _threadId;
	}

	/// @brief
	/// @param resource
	void ResourceHandleBase::Release(Resource& resource)
	{
		ResourceManager::Release(resource);
	}

	/// @brief The count goes from 1 to 0 under the lock only, as it goes back from 0 to 1 (GetResource): a resource without handle is so for
	/// the manager, and it stays as long as one may reach it
	/// @param resource
	void ResourceManager::Release(Resource& resource)
	{
		ResourceManager* resourceManager = GetInstance();
		if (resourceManager == nullptr) // Outlived it (see ~ResourceManager)
		{
			if (resource._handleCount.fetch_sub(1, std::memory_order_acq_rel) == 1)
			{
				Delete(&resource);
			}
			return;
		}

		bool deleteAtOnce = false;
		{
			std::scoped_lock lock(resourceManager->_mutex);
			if (resource._handleCount.fetch_sub(1, std::memory_order_acq_rel) != 1)
			{
				return; // Taken back meanwhile
			}

			if (resource._state == Resource::State::Loading)
			{
				return; // Its loading goes on: released once over (see LoadOnThisThread)
			}
			if (resource._state == Resource::State::Failed)
			{
				resourceManager->_detachedResources.PushBack(&resource);
			}
			else
			{
				auto it = resourceManager->_resources.find(resource._uid);
				if (it == resourceManager->_resources.end() || it->second != &resource)
				{
					Assert(false); // Not one of its resources: of a manager destroyed then replaced
					resourceManager->_detachedResources.PushBack(&resource);
					return;
				}

				if (resource._state == Resource::State::Queued) // Canceled, not wanted anymore
				{
					resourceManager->Dequeue(resource);
					resourceManager->SetFailed(resource);
					resourceManager->_loadedCondition.notify_all(); // CancelLoads waits for the queue too
				}
				else
				{
					resourceManager->SetReleased(resource);
				}
			}
			deleteAtOnce = resourceManager->DeletesAtOnce();
		}

		if (deleteAtOnce)
		{
			resourceManager->DestroyReleasedResources();
		}
	}

	/// @brief
	/// @param resource
	void ResourceManager::SetReleased(Resource& resource)
	{
		Assert(resource._state == Resource::State::Loaded);
		if (resource._outdated)
		{
			_detachedResources.PushBack(&resource); // Never taken back: read again when wanted
			_resources.erase(resource._uid);
			return;
		}

		resource._state = Resource::State::Released;
		resource._releaseFrame = _frame;
		if (resource._inReleasedList == false)
		{
			resource._inReleasedList = true;
			_releasedResources.PushBack(resource._uid);
		}
	}

	/// @brief
	/// @param resource
	void ResourceManager::Delete(Resource* resource)
	{
		resource->GetReflectionDescriptorV().DeleteInstance(resource);
	}

	/// @brief
	/// @param all
	/// @param resourcesToDelete
	void ResourceManager::CollectResourcesToDelete(bool all, Vector<Resource*>& resourcesToDelete)
	{
		for (Resource* resource : _detachedResources)
		{
			resourcesToDelete.PushBack(resource);
		}
		_detachedResources.Clear();

		uint32_t keptCount = 0;
		for (uint32_t index = 0; index < _releasedResources.Size(); ++index)
		{
			const UID uid = _releasedResources[index];
			auto      it = _resources.find(uid);
			if (it == _resources.end())
			{
				continue;
			}
			Resource& resource = *it->second;
			if (resource._state != Resource::State::Released) // Taken back
			{
				resource._inReleasedList = false;
				continue;
			}
			if (all == false && _frame - resource._releaseFrame < _releaseDelay)
			{
				_releasedResources[keptCount] = uid;
				++keptCount;
				continue;
			}
			resourcesToDelete.PushBack(&resource);
			_resources.erase(it);
		}
		_releasedResources.Resize(keptCount);
	}

	/// @brief
	void ResourceManager::StartDeferringDeletions()
	{
		std::scoped_lock lock(_mutex);
		_deferringDeletions = true;
	}

	/// @brief
	void ResourceManager::StopDeferringDeletions()
	{
		Assert(Thread::GetCurrentThreadId() == _threadId);

		CancelLoads();
		{
			std::scoped_lock lock(_mutex);
			_deferringDeletions = false;
		}
		DestroyReleasedResources();
	}

	/// @brief
	void ResourceManager::EndFrame()
	{
		Assert(Thread::GetCurrentThreadId() == _threadId);

		Vector<Resource*> resourcesToDelete;
		{
			std::scoped_lock lock(_mutex);
			CollectResourcesToDelete(false, resourcesToDelete);
			++_frame;
		}

		// Out of the lock: a resource deleted releases the ones it references, deleted at a next frame
		PROFILER_SCOPED_EVENT("ResourceManager::Delete");
		for (Resource* resource : resourcesToDelete)
		{
			Delete(resource);
		}
	}

	/// @brief
	void ResourceManager::DestroyReleasedResources()
	{
		Assert(Thread::GetCurrentThreadId() == _threadId);

		PROFILER_SCOPED_EVENT("ResourceManager::Delete");
		while (true)
		{
			Vector<Resource*> resourcesToDelete;
			{
				std::scoped_lock lock(_mutex);
				CollectResourcesToDelete(true, resourcesToDelete);
			}
			if (resourcesToDelete.Empty())
			{
				return;
			}
			for (Resource* resource : resourcesToDelete) // Releases the ones it references: deleted at the next loop
			{
				Delete(resource);
			}
		}
	}
}
