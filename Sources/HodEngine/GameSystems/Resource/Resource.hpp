#pragma once
#include "HodEngine/GameSystems/Export.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"

#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Reflection/ReflectionMacros.hpp"
#include "HodEngine/Core/UID.hpp"

#include <memory>

namespace hod::inline gamesystems
{
	class ResourceContainer;

	/// @brief What an asset is cooked into, loaded by the ResourceManager and shared by who references it (ResourceRef).
	///
	/// Its destructor runs some time after its last reference is gone (see ResourceManager), on the main thread, with other resources in an
	/// order not to count on. So it:
	/// - only touches what the resource owns, never another resource but through the ResourceRef keeping it;
	/// - does nothing the game would see or wait for, and loads nothing;
	/// - has no GPU to wait for: the RHI keeps what a frame in flight uses.
	class HOD_GAME_SYSTEMS_API Resource : public std::enable_shared_from_this<Resource>
	{
		REFLECTED_CLASS_NO_PARENT(Resource)

	public:
		struct Data
		{
			void*    _buffer = nullptr;
			uint32_t _size = 0;
		};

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

		void SetUid(const UID& uid)
		{
			_uid = uid;
		}

		virtual bool Initialize(const ResourceContainer& resourceContainer) = 0;

	private:
		UID _uid;
	};
}
