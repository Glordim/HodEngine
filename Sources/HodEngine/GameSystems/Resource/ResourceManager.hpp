#pragma once
#include "HodEngine/GameSystems/Export.hpp"

#include "HodEngine/Core/Reflection/ReflectionMacros.hpp"
#include "HodEngine/Core/Thread/Thread.hpp"
#include "HodEngine/Core/UID.hpp"
#include "HodEngine/Core/Vector.hpp"
#include "HodEngine/GameSystems/Resource/ResourceContainer.hpp"
#include "HodEngine/GameSystems/Resource/ResourceHandle.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRequest.hpp"
#include <HodEngine/Core/FileSystem/Path.hpp>
#include <map>

#include "HodEngine/Core/Singleton.hpp"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>

#undef FindResource

namespace hod::inline gamesystems
{
	class Resource;

	/// @brief The resources by UID: loaded once, shared by who references them (ResourceHandle, ResourceRef).
	///
	/// While the frames are made (from StartDeferringDeletions to StopDeferringDeletions, by the application's loop), one released (its last
	/// reference gone) isn't deleted at once: it stays loaded until EndFrame (once the frame is executed: what the frame recorded points to what it
	/// owns) and for its release delay after it; wanted again meanwhile, it is taken back as it is, nothing read again (unless Reload says its
	/// file changed). Out of them (starting up,
	/// shutting down), it is deleted at once: each step frees what it releases while what it needs is still there.
	/// Once EndFrame finds its delay over, it is deleted by a job of the BackgroundScheduler (one for those of a frame, Low: the frame doesn't wait
	/// for them; without a scheduler, by EndFrame itself); out of the frames, at once by the thread of the manager (the one that created it, the
	/// application's main thread). Released by another thread then, it waits for the next EndFrame or DestroyReleasedResources (the manager's
	/// destruction at the latest). See Resource for what its destructor can count on.
	///
	/// Wanted from any thread: loaded once, by the first one wanting it, the others waiting for it. Or asked for (Request: what SoftResourceRef::Preload
	/// does), without waiting: queued, the needed ones first, loaded by the threads of the BackgroundScheduler (created before the manager, destroyed
	/// after it; without it, by the first one wanting it). One asked for then wanted before they get to it is loaded by the thread wanting it. Resources
	/// wanting each other are refused, whatever the threads loading them
	class HOD_GAME_SYSTEMS_API ResourceManager : public Singleton<ResourceManager>
	{
		friend class Singleton<ResourceManager>;
		friend class hod::Allocator;
		friend class ResourceHandleBase;
		friend class ResourceRequest;

	public:
		/// @brief The frames a resource released stays loaded after the one it is released in, by default
		static constexpr uint32_t DefaultReleaseDelay = 3;

	public:
		// Before anything is loaded: read by the threads loading the resources, which call the callbacks, several at once
		void SetResourceDirectory(const Path& directory);
		void SetFileNotFoundCallback(const std::function<bool(const UID&)>& callback) { _fileNotFoundCallback = callback; }
		void SetCheckUpToDateCallback(std::function<bool(const UID&, const ResourceContainer&)> callback) { _checkUpToDateCallback = callback; }

		/// @brief The frames a resource released stays loaded after the one it is released in, to be taken back. 0: deleted at the end of its frame
		void     SetReleaseDelay(uint32_t frames);
		uint32_t GetReleaseDelay() const;

		/// @return nullptr (with an error) if it can't be loaded
		ResourceHandle<Resource> GetResource(const ReflectionDescriptor& reflectionDescriptor, const UID& uid);

		template<typename _Resource_>
		ResourceHandle<_Resource_> GetResource(const UID& uid);

		/// @brief As GetResource, what a reference keeps of it: its failure too
		ResourceRequest Load(const ReflectionDescriptor& reflectionDescriptor, const UID& uid);
		/// @brief Asked for, without waiting: loaded by a thread of the BackgroundScheduler, or by the first one waiting for it (ResourceRequest::Wait,
		/// GetResource)
		ResourceRequest Request(const ReflectionDescriptor& reflectionDescriptor, const UID& uid, ResourceRequest::Priority priority);

		/// @brief Cancels what is preloaded, its loading not started (its requests failed), and waits for what is being loaded: no code of a resource
		/// runs on another thread anymore. Before unloading a module, with DestroyReleasedResources; done once the frames are over
		/// (StopDeferringDeletions). On the thread of the manager
		void CancelLoads();

		/// @brief What is loaded of it is outdated: its file changed (an asset saved, imported again, pulled...), or it was changed in memory
		/// without being saved (an editor tab closed). Loads nothing, cooks nothing: one not loaded is left as it is (read, cooked if needed, when
		/// wanted). Released, it is dropped, read again when wanted; still referenced, it stays as it is for those referencing it, never taken back
		/// once released (reloading it in place, for them, is per type and to come). From any thread
		void Reload(const UID& uid);

		/// @brief The frames start (the application's loop): a resource released waits for EndFrame and its delay
		void StartDeferringDeletions();
		/// @brief The frames are over: what is preloaded is canceled (CancelLoads), the resources released are deleted, the next ones at once. On the thread
		/// of the manager
		void StopDeferringDeletions();

		/// @brief Once a frame is executed: the resources released for longer than the release delay deleted, by a job of the BackgroundScheduler (by
		/// EndFrame itself without one). On the thread of the manager
		void EndFrame();

		/// @brief Until what EndFrame gave to the BackgroundScheduler is deleted (a job not started run by this thread): their memory freed, their
		/// modules' code not needed anymore. On the thread of the manager
		void WaitForDeletions();

		/// @brief Deletes the resources released, at once, whatever the delay, and waits for the deletions given to the BackgroundScheduler (see
		/// WaitForDeletions): before unloading a module (their code may be needed to delete them), before the renderer goes, to free a level
		/// left before the next one is loaded. On the thread of the manager
		void DestroyReleasedResources();

	protected:
		ResourceManager() = default;
		~ResourceManager() override;

	private:
		/// @brief A thread waiting for a resource another one is loading
		struct WaitingThread
		{
			Thread::Id      _thread = Thread::InvalidId;
			const Resource* _resource = nullptr;
		};

	private:
		Path GetPath(const UID& uid) const;
		/// @brief Cooked first, if missing or outdated (in the editor, see the callbacks)
		bool ReadAndInitialize(Resource& resource, const UID& uid) const;

		/// @brief Taken back if it was released, created if it isn't one of the resources: Queued, not in the queue. Without a handle maybe: to make. Locked
		Resource& FindOrCreate(const ReflectionDescriptor& reflectionDescriptor, const UID& uid);

		/// @brief Once it is loaded, by this thread or another (see ResourceRequest::Wait)
		/// @param resource referenced by the caller
		bool Wait(Resource& resource);
		bool Wait(Resource& resource, std::unique_lock<std::mutex>& lock);
		/// @brief Whether waiting for this resource would never end: its loading waits for what this thread is loading. Locked
		bool WouldWaitForever(const Resource& resource) const;
		/// @brief Loaded by this thread, the lock released meanwhile
		void LoadOnThisThread(Resource& resource, std::unique_lock<std::mutex>& lock);
		/// @brief Its loading failed or canceled: not one of the resources anymore. Locked
		void SetFailed(Resource& resource);

		// The queue of what is asked for, locked
		void Enqueue(Resource& resource, ResourceRequest::Priority priority);
		void Dequeue(const Resource& resource);

		/// @brief Loads the first one queued, on a thread of the BackgroundScheduler: one pushed for each one queued (see Enqueue), of its priority. Points
		/// to no resource: nothing to load once it starts (loaded by who waited for it, canceled), it does nothing
		class LoadNextJob;
		/// @brief On the thread of a LoadNextJob
		void RunLoadNextJob(LoadNextJob& job);

		/// @brief Deletes the resources of a frame, on a thread of the BackgroundScheduler (see EndFrame)
		class DeleteJob;

		/// @brief One more handle of its resource. Locked
		static ResourceHandle<Resource> MakeHandle(Resource& resource);
		/// @brief Loaded, without any handle: kept to be taken back, or to delete. Locked
		void SetReleased(Resource& resource);
		/// @brief The resources to delete: released for longer than the delay (all of them if all), detached. Locked
		void CollectResourcesToDelete(bool all, Vector<Resource*>& resourcesToDelete);

		/// @brief Not deferring and on the thread of the manager: what is to delete is deleted at once
		bool DeletesAtOnce() const;

		/// @brief What may be the last handle of its resource is gone (see ResourceHandleBase::Reset), from any thread
		static void Release(Resource& resource);
		static void Delete(Resource* resource);

	private:
		Path _directory;

		const Thread::Id _threadId = Thread::GetCurrentThreadId(); // The only one deleting the resources

		mutable std::mutex       _mutex;
		std::condition_variable  _loadedCondition; // A resource isn't Loading anymore
		std::map<UID, Resource*> _resources;       // Not the Failed ones
		Vector<UID>              _releasedResources; // Released (once each, see Resource::_inReleasedList), in the order they were
		Vector<Resource*>        _detachedResources; // To delete, out of _resources: failed to load, canceled, outdated (see Reload)
		uint64_t                 _frame = 0;
		bool                     _deferringDeletions = false;
		uint32_t                 _releaseDelay = DefaultReleaseDelay;

		Vector<Resource*>     _queue;           // Queued: the needed ones, then the preloaded ones
		uint32_t              _neededCount = 0; // In the queue
		uint32_t              _loadingCount = 0; // Loading, by any thread
		Vector<WaitingThread> _waitingThreads;
		Vector<LoadNextJob*>  _pendingJobs;         // Pushed, not started: canceled when the manager goes, never reaching it once it is gone
		uint32_t              _runningJobCount = 0; // Started, not over
		Vector<DeleteJob*>    _deleteJobs;          // Pushed by EndFrame, the thread of the manager's only: deleted once over

		std::function<bool(const UID&)> _fileNotFoundCallback = nullptr;
		std::function<bool(const UID&, const ResourceContainer&)> _checkUpToDateCallback = nullptr;
	};
}

#include "ResourceManager.inl"
