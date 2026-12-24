#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRequest.hpp"

#include "HodEngine/GameSystems/Resource/Resource.hpp"
#include "HodEngine/GameSystems/Resource/ResourceManager.hpp"

namespace hod::inline gamesystems
{
	/// @brief
	/// @param uid
	/// @return
	bool ResourceRequest::IsFor(const UID& uid) const
	{
		return _resource != nullptr && _resource->GetUid() == uid;
	}

	/// @brief
	/// @return
	bool ResourceRequest::IsQueued() const
	{
		return _resource != nullptr && _resource->_state == Resource::State::Queued;
	}

	/// @brief
	/// @return
	bool ResourceRequest::IsLoading() const
	{
		if (_resource == nullptr)
		{
			return false;
		}
		const Resource::State state = _resource->_state;
		return state == Resource::State::Queued || state == Resource::State::Loading;
	}

	/// @brief
	/// @return
	bool ResourceRequest::IsLoaded() const
	{
		return _resource != nullptr && _resource->_state == Resource::State::Loaded;
	}

	/// @brief
	/// @return
	bool ResourceRequest::HasFailed() const
	{
		return _resource != nullptr && _resource->_state == Resource::State::Failed;
	}

	/// @brief
	/// @return
	ResourceHandle<Resource> ResourceRequest::Get() const
	{
		return IsLoaded() ? _resource : nullptr;
	}

	/// @brief
	/// @return
	ResourceHandle<Resource> ResourceRequest::Wait() const
	{
		if (_resource != nullptr && IsLoaded() == false)
		{
			ResourceManager* resourceManager = ResourceManager::GetInstance();
			if (resourceManager == nullptr || resourceManager->Wait(*_resource) == false)
			{
				return nullptr;
			}
		}
		return _resource;
	}
}
