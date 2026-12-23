#pragma once
#include "HodEngine/GameSystems/Export.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"

#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Reflection/ReflectionMacros.hpp"
#include "HodEngine/Core/Thread/Thread.hpp"
#include "HodEngine/Core/UID.hpp"

#include <atomic>

namespace hod::inline gamesystems
{
	class ResourceContainer;

	/// @brief What an asset is cooked into, loaded by the ResourceManager and shared by who references it (ResourceHandle, ResourceRef, SoftResourceRef).
	///
	/// Its constructor only builds it, empty (under the manager's lock): Initialize reads what it is made of, on the thread wanting it or on one of the
	/// BackgroundScheduler's, several resources at once, while the game runs. So it only touches what the resource owns and what is made for several
	/// threads (the RHI's creation, the manager), never what another thread uses: another resource is read, not changed. The same goes for what it
	/// builds: the constructors and property setters of a data struct, of a component (see Component)...
	///
	/// Its destructor runs some time after its last reference is gone (see ResourceManager): while the game runs, on a thread of the
	/// BackgroundScheduler (out of the frames, on the main thread), with other resources, in an order not to count on. So, as Initialize, it:
	/// - only touches what the resource owns and what is made for several threads (the RHI's release, the manager), never another resource
	///   but through the ResourceRef or ResourceHandle keeping it; the same goes for what it deletes: the destructors of a data struct, of a
	///   component never constructed;
	/// - does nothing the game would see or wait for, and loads nothing;
	/// - has no GPU to wait for: the RHI keeps what a frame in flight uses.
	///
	/// What the manager keeps of it (its handles, its state) is in it, for the manager and the handles only
	class HOD_GAME_SYSTEMS_API Resource
	{
		REFLECTED_CLASS_NO_PARENT(Resource)

		friend class ResourceHandleBase;
		friend class ResourceManager;
		friend class ResourceRequest;

	public:
		struct Data
		{
			void*    _buffer = nullptr;
			uint32_t _size = 0;
		};

		/// @brief Whether it is only referenced by SoftResourceRef, never loaded with what references it (a ResourceRef, which refuses it): a scene, a
		/// level would load the next one, which would load the one after...
		static constexpr bool SoftReferenceOnly = false;

	public:
		Resource() = default;
		Resource(const Resource&) = delete;
		Resource(Resource&&) = delete;
		virtual ~Resource() = default;

		Resource& operator=(const Resource&) = delete;
		Resource& operator=(Resource&&) = delete;

	public:
		const UID& GetUid() const
		{
			return _uid;
		}

		virtual bool Initialize(const ResourceContainer& resourceContainer) = 0;

	private:
		enum class State : uint8_t
		{
			Queued,   // asked for, its loading not started: by a thread of the BackgroundScheduler, or by the first one waiting for it
			Loading,  // by _loadingThread, the others wanting it wait
			Loaded,   // referenced by a handle
			Released, // no handle anymore: to delete, unless it is wanted again before (see ResourceManager::SetReleaseDelay)
			Failed,   // couldn't be loaded, or canceled: not the manager's anymore (wanted again, it is read again), kept for those who asked for it
		};

	private:
		UID                   _uid;
		std::atomic<uint32_t> _handleCount = 0; // From 1 to 0 (the last handle gone) and from 0 to 1 (taken back) under the manager's lock only
		std::atomic<State>    _state = State::Queued; // Changed under the manager's lock only, read by the requests without it
		bool                  _inReleasedList = false;
		bool                  _outdated = false; // See ResourceManager::Reload: dropped once released
		Thread::Id            _loadingThread = Thread::InvalidId;
		uint64_t              _releaseFrame = 0;
	};
}
