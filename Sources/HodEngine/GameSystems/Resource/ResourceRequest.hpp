#pragma once
#include "HodEngine/GameSystems/Export.hpp"
#include "HodEngine/GameSystems/Resource/ResourceHandle.hpp"

#include <HodEngine/Core/UID.hpp>

#include <cstdint>

namespace hod::inline gamesystems
{
	/// @brief A resource asked for, loaded or not yet (ResourceManager::Request, ResourceManager::Load): what a reference keeps of it (ResourceRefBase).
	/// Counts as a handle, which is only given once the resource is loaded: let go of before it is, its loading is canceled if it isn't started
	class HOD_GAME_SYSTEMS_API ResourceRequest
	{
		friend class ResourceManager;

	public:
		/// @brief The order of what is asked for, in each the first one asked for first
		enum class Priority : uint8_t
		{
			Needed,    // Something is waiting for it, or about to: the mandatory references of what is being loaded
			Preloaded, // For later
		};

	public:
		/// @brief Whether it is for this resource; none by default
		bool IsFor(const UID& uid) const;

		/// @brief Its loading not started, by any thread
		bool IsQueued() const;
		/// @brief Asked for and not there yet: queued or being loaded
		bool IsLoading() const;
		bool IsLoaded() const;
		/// @brief It couldn't be loaded, or it was canceled (ResourceManager::CancelLoads)
		bool HasFailed() const;

		/// @return null while it isn't loaded
		ResourceHandle<Resource> Get() const;

		/// @brief Once it is loaded: by the thread calling it if its loading isn't started, which waits for it otherwise
		/// @return null if it can't be loaded (an error was given), or if it is wanted by its own loading
		ResourceHandle<Resource> Wait() const;

	private:
		ResourceHandle<Resource> _resource; // Never given while it isn't loaded
	};
}
