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
	ResourceHandle<Resource> ResourceManager::GetResource(const ReflectionDescriptor& reflectionDescriptor, const UID& uid)
	{
		const Thread::Id thisThread = Thread::GetCurrentThreadId();
		Resource*        resource = nullptr; // Loading by this thread: nobody else removes it
		{
			std::unique_lock lock(_mutex);
			while (true)
			{
				auto it = _resources.find(uid);
				if (it == _resources.end())
				{
					resource = reflectionDescriptor.CreateInstance<Resource>(); // Built only, empty (see Resource)
					resource->_uid = uid;
					resource->_loadingThread = thisThread;
					_resources.emplace(uid, resource);
					break;
				}

				Resource& found = *it->second;
				if (found._state == Resource::State::Loading)
				{
					if (found._loadingThread == thisThread)
					{
						OUTPUT_ERROR("ResourceManager::GetResource: resource {} wanted by its own loading: resources referencing each other, one of these references has to be a "
						             "SoftResourceRef",
						             uid.ToString());
						return nullptr;
					}
					_loadedCondition.wait(lock);
					continue; // It may be gone: failed
				}

				found._state = Resource::State::Loaded; // Released: taken back (one outdated isn't kept, see Reload)
				return MakeHandle(found);
			}
		}

		const bool loaded = Load(*resource, uid);

		std::unique_lock lock(_mutex);
		_loadedCondition.notify_all();
		if (loaded == false)
		{
			_resources.erase(uid);
			_detachedResources.PushBack(resource); // Deleted on the thread of the manager, as the others
			const bool deleteAtOnce = DeletesAtOnce();
			lock.unlock();
			if (deleteAtOnce)
			{
				DestroyReleasedResources();
			}
			return nullptr;
		}
		resource->_state = Resource::State::Loaded; // Outdated already if Reload was called meanwhile: it may have read the previous file
		return MakeHandle(*resource);
	}

	/// @brief
	/// @param uid
	void ResourceManager::Reload(const UID& uid)
	{
		bool deleteAtOnce = false;
		{
			std::lock_guard lock(_mutex);
			auto            it = _resources.find(uid);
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
			else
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
			std::lock_guard lock(resourceManager->_mutex);
			if (resource._handleCount.fetch_sub(1, std::memory_order_acq_rel) != 1)
			{
				return; // Taken back meanwhile
			}

			auto it = resourceManager->_resources.find(resource._uid);
			if (it == resourceManager->_resources.end() || it->second != &resource)
			{
				Assert(false); // Not one of its resources: of a manager destroyed then replaced
				resourceManager->_detachedResources.PushBack(&resource);
				return;
			}

			Assert(resource._state == Resource::State::Loaded);
			if (resource._outdated)
			{
				resourceManager->_detachedResources.PushBack(&resource); // Never taken back: read again when wanted
				resourceManager->_resources.erase(it);
			}
			else
			{
				resource._state = Resource::State::Released;
				resource._releaseFrame = resourceManager->_frame;
				if (resource._inReleasedList == false)
				{
					resource._inReleasedList = true;
					resourceManager->_releasedResources.PushBack(resource._uid);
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
