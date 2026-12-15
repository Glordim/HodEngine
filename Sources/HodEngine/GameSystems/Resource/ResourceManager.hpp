#pragma once
#include "HodEngine/GameSystems/Export.hpp"

#include "HodEngine/Core/Reflection/ReflectionMacros.hpp"
#include "HodEngine/Core/Thread/Thread.hpp"
#include "HodEngine/Core/UID.hpp"
#include "HodEngine/Core/Vector.hpp"
#include "HodEngine/GameSystems/Resource/ResourceContainer.hpp"
#include <HodEngine/Core/FileSystem/Path.hpp>
#include <map>

#include "HodEngine/Core/Singleton.hpp"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>

#undef FindResource

namespace hod::inline gamesystems
{
	class Resource;

	/// @brief The resources by UID: loaded once, shared by who references them (std::shared_ptr, ResourceRef).
	///
	/// While the frames are made (from StartDeferringDeletions to StopDeferringDeletions, by the application's loop), one released (its last
	/// reference gone) isn't deleted at once: it stays loaded until EndFrame (once the frame is executed: what the frame recorded points to what it
	/// owns) and for its release delay after it; wanted again meanwhile, it is taken back as it is, nothing read again (unless Reload says its
	/// file changed). Out of them (starting up,
	/// shutting down), it is deleted at once: each step frees what it releases while what it needs is still there.
	/// It is always deleted on the thread of the manager (the one that created it, the application's main thread), whoever released it: released
	/// by another thread, it waits for the next EndFrame or DestroyReleasedResources (the manager's destruction at the latest). See Resource for
	/// what its destructor can count on.
	///
	/// Wanted from any thread: loaded once, by the first one wanting it, the others waiting for it
	class HOD_GAME_SYSTEMS_API ResourceManager : public Singleton<ResourceManager>
	{
		friend class Singleton<ResourceManager>;
		friend class hod::Allocator;

	public:
		/// @brief The frames a resource released stays loaded after the one it is released in, by default
		static constexpr uint32_t DefaultReleaseDelay = 3;

	public:
		void SetResourceDirectory(const Path& directory);
		void SetFileNotFoundCallback(const std::function<bool(const UID&)>& callback) { _fileNotFoundCallback = callback; }
		void SetCheckUpToDateCallback(std::function<bool(const UID&, const ResourceContainer&)> callback) { _checkUpToDateCallback = callback; }

		/// @brief The frames a resource released stays loaded after the one it is released in, to be taken back. 0: deleted at the end of its frame
		void     SetReleaseDelay(uint32_t frames);
		uint32_t GetReleaseDelay() const;

		/// @return nullptr (with an error) if it can't be loaded
		std::shared_ptr<Resource> GetResource(const ReflectionDescriptor& reflectionDescriptor, const UID& uid);

		template<typename _Resource_>
		std::shared_ptr<_Resource_> GetResource(const UID& uid);

		/// @brief What is loaded of it is outdated: its file changed (an asset saved, imported again, pulled...), or it was changed in memory
		/// without being saved (an editor tab closed). Loads nothing, cooks nothing: one not loaded is left as it is (read, cooked if needed, when
		/// wanted). Released, it is dropped, read again when wanted; still referenced, it stays as it is for those referencing it, never taken back
		/// once released (reloading it in place, for them, is per type and to come). From any thread
		void Reload(const UID& uid);

		/// @brief The frames start (the application's loop): a resource released waits for EndFrame and its delay
		void StartDeferringDeletions();
		/// @brief The frames are over: the resources released are deleted, the next ones at once. On the thread of the manager
		void StopDeferringDeletions();

		/// @brief Once a frame is executed: deletes the resources released for longer than the release delay. On the thread of the manager
		void EndFrame();

		/// @brief Deletes the resources released, at once, whatever the delay: before unloading a module (their code may be needed to delete
		/// them), before the renderer goes, to free a level left before the next one is loaded. On the thread of the manager
		void DestroyReleasedResources();

	protected:
		ResourceManager() = default;
		~ResourceManager() override;

	private:
		enum class State : uint8_t
		{
			Loading,  // by _loadingThread, the others wanting it wait
			Loaded,   // referenced
			Released, // to delete, unless it is wanted again before (see SetReleaseDelay)
		};

		struct Entry
		{
			Resource*               _resource = nullptr;
			std::weak_ptr<Resource> _shared;
			uint32_t                _sharedCount = 0; // The std::shared_ptr made for it (see Share) whose deleter didn't run yet: 0, released
			State                   _state = State::Loading;
			bool                    _inReleasedList = false;
			bool                    _outdated = false; // See Reload: dropped once released
			Thread::Id              _loadingThread = Thread::InvalidId;
			uint64_t                _releaseFrame = 0;
		};

	private:
		Path GetPath(const UID& uid) const;
		/// @brief Cooked first, if missing or outdated (in the editor, see the callbacks)
		bool Load(Resource& resource, const UID& uid) const;

		/// @brief A std::shared_ptr of its resource, of a new family (none is alive): Release once it is gone. Locked
		std::shared_ptr<Resource> Share(Entry& entry);
		/// @brief The resources to delete: released for longer than the delay (all of them if all), detached. Locked
		void CollectResourcesToDelete(bool all, Vector<Resource*>& resourcesToDelete);

		/// @brief Not deferring and on the thread of the manager: what is to delete is deleted at once
		bool DeletesAtOnce() const;

		/// @brief The deleter of the std::shared_ptr made by Share, from any thread
		static void Release(Resource* resource);
		static void Delete(Resource* resource);

	private:
		Path _directory;

		const Thread::Id _threadId = Thread::GetCurrentThreadId(); // The only one deleting the resources

		mutable std::mutex      _mutex;
		std::condition_variable _loadedCondition; // A resource isn't Loading anymore
		std::map<UID, Entry>    _entries;
		Vector<UID>             _releasedResources; // Their entries Released (once each, see _inReleasedList), in the order they were
		Vector<Resource*>       _detachedResources; // To delete, without entry: failed to load, outdated (see Reload)
		uint64_t                _frame = 0;
		bool                    _deferringDeletions = false;
		uint32_t                _releaseDelay = DefaultReleaseDelay;

		std::function<bool(const UID&)> _fileNotFoundCallback = nullptr;
		std::function<bool(const UID&, const ResourceContainer&)> _checkUpToDateCallback = nullptr;
	};
}

#include "ResourceManager.inl"
