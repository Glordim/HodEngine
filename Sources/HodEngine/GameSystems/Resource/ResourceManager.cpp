#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"
#include "HodEngine/GameSystems/Resource/ResourceManager.hpp"

#include "HodEngine/GameSystems/Resource/ResourceContainer.hpp"

#include "HodEngine/Core/Assert.hpp"
#include "HodEngine/Core/Profiler.hpp"
#include "HodEngine/GameSystems/Resource/Resource.hpp"
#include "HodEngine/GameSystems/Resource/ResourceVariant.hpp"

#include "HodEngine/Core/Output/OutputService.hpp"

#undef FindResource

namespace hod::inline gamesystems
{
	/// @brief The resources released deleted; those still referenced are deleted once released, at once (see Release)
	ResourceManager::~ResourceManager()
	{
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
		std::lock_guard lock(_mutex);
		_releaseDelay = frames;
	}

	/// @brief
	/// @return
	uint32_t ResourceManager::GetReleaseDelay() const
	{
		std::lock_guard lock(_mutex);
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
	bool ResourceManager::Load(Resource& resource, const UID& uid) const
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
	std::shared_ptr<Resource> ResourceManager::GetResource(const ReflectionDescriptor& reflectionDescriptor, const UID& uid)
	{
		const Thread::Id thisThread = Thread::GetCurrentThreadId();
		{
			std::unique_lock lock(_mutex);
			while (true)
			{
				auto it = _entries.find(uid);
				if (it == _entries.end())
				{
					Entry& entry = _entries[uid];
					entry._loadingThread = thisThread;
					break;
				}

				Entry& entry = it->second;
				if (entry._state == State::Loading)
				{
					if (entry._loadingThread == thisThread)
					{
						OUTPUT_ERROR("ResourceManager::GetResource: resource {} wanted by its own loading (resources referencing each other)", uid.ToString());
						return nullptr;
					}
					_loadedCondition.wait(lock);
					continue; // Its entry may be gone: failed
				}

				if (entry._state == State::Loaded)
				{
					std::shared_ptr<Resource> shared = entry._shared.lock();
					return shared != nullptr ? shared : Share(entry); // nullptr: its last reference is going, its deleter not run yet
				}

				// Released: taken back (one outdated isn't kept, see Reload)
				entry._state = State::Loaded;
				return Share(entry);
			}
		}

		Resource* resource = reflectionDescriptor.CreateInstance<Resource>();
		resource->SetUid(uid);
		const bool loaded = Load(*resource, uid);

		std::unique_lock lock(_mutex);
		_loadedCondition.notify_all();
		if (loaded == false)
		{
			_entries.erase(uid);
			_detachedResources.PushBack(resource); // Deleted on the thread of the manager, as the others
			const bool deleteAtOnce = DeletesAtOnce();
			lock.unlock();
			if (deleteAtOnce)
			{
				DestroyReleasedResources();
			}
			return nullptr;
		}
		Entry& entry = _entries[uid];
		entry._resource = resource;
		entry._state = State::Loaded; // Outdated already if Reload was called meanwhile: it may have read the previous file
		return Share(entry);
	}

	/// @brief
	/// @param uid
	void ResourceManager::Reload(const UID& uid)
	{
		bool deleteAtOnce = false;
		{
			std::lock_guard lock(_mutex);
			auto            it = _entries.find(uid);
			if (it == _entries.end())
			{
				return;
			}
			Entry& entry = it->second;
			if (entry._state == State::Released)
			{
				_detachedResources.PushBack(entry._resource);
				_entries.erase(it);
				deleteAtOnce = DeletesAtOnce();
			}
			else
			{
				entry._outdated = true;
			}
		}

		if (deleteAtOnce)
		{
			DestroyReleasedResources();
		}
	}

	/// @brief
	/// @param entry
	/// @return
	std::shared_ptr<Resource> ResourceManager::Share(Entry& entry)
	{
		std::shared_ptr<Resource> shared(entry._resource, &ResourceManager::Release);
		entry._shared = shared;
		++entry._sharedCount;
		return shared;
	}

	/// @brief Locked
	/// @return
	bool ResourceManager::DeletesAtOnce() const
	{
		return _deferringDeletions == false && Thread::GetCurrentThreadId() == _threadId;
	}

	/// @brief
	/// @param resource
	void ResourceManager::Release(Resource* resource)
	{
		ResourceManager* resourceManager = GetInstance();
		if (resourceManager == nullptr)
		{
			Delete(resource); // Outlived it
			return;
		}

		bool deleteAtOnce = false;
		{
			std::lock_guard lock(resourceManager->_mutex);
			auto            it = resourceManager->_entries.find(resource->GetUid());
			if (it == resourceManager->_entries.end() || it->second._resource != resource)
			{
				Assert(false); // Not one of its entries: never released twice
				resourceManager->_detachedResources.PushBack(resource);
				return;
			}

			Entry& entry = it->second;
			Assert(entry._sharedCount > 0);
			--entry._sharedCount;
			if (entry._sharedCount == 0 && entry._state == State::Loaded && entry._outdated)
			{
				resourceManager->_detachedResources.PushBack(resource); // Never taken back: read again when wanted
				resourceManager->_entries.erase(it);
				deleteAtOnce = resourceManager->DeletesAtOnce();
			}
			else if (entry._sharedCount == 0 && entry._state == State::Loaded)
			{
				entry._state = State::Released;
				entry._releaseFrame = resourceManager->_frame;
				if (entry._inReleasedList == false)
				{
					entry._inReleasedList = true;
					resourceManager->_releasedResources.PushBack(it->first);
				}
				deleteAtOnce = resourceManager->DeletesAtOnce();
			}
		}

		if (deleteAtOnce)
		{
			resourceManager->DestroyReleasedResources();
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
			auto      it = _entries.find(uid);
			if (it == _entries.end())
			{
				continue;
			}
			Entry& entry = it->second;
			if (entry._state != State::Released) // Taken back
			{
				entry._inReleasedList = false;
				continue;
			}
			if (all == false && _frame - entry._releaseFrame < _releaseDelay)
			{
				_releasedResources[keptCount] = uid;
				++keptCount;
				continue;
			}
			resourcesToDelete.PushBack(entry._resource);
			_entries.erase(it);
		}
		_releasedResources.Resize(keptCount);
	}

	/// @brief
	void ResourceManager::StartDeferringDeletions()
	{
		std::lock_guard lock(_mutex);
		_deferringDeletions = true;
	}

	/// @brief
	void ResourceManager::StopDeferringDeletions()
	{
		Assert(Thread::GetCurrentThreadId() == _threadId);
		{
			std::lock_guard lock(_mutex);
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
			std::lock_guard lock(_mutex);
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
				std::lock_guard lock(_mutex);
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
