#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/GameSystems/Resource/ResourceLoadProgress.hpp"

namespace hod::inline gamesystems
{
	/// @brief
	/// @return
	float ResourceLoadProgress::Get() const
	{
		std::scoped_lock lock(_mutex);
		if (_tracked == false)
		{
			return 0.0f;
		}
		if (_count == 0)
		{
			return 1.0f;
		}

		uint32_t doneCount = _count - _requests.Size(); // Let go of: the loading is over
		for (const ResourceRequest& request : _requests)
		{
			if (request.IsLoading() == false) // There, failed, or nothing asked for
			{
				++doneCount;
			}
		}
		return static_cast<float>(doneCount) / static_cast<float>(_count);
	}

	/// @brief
	void ResourceLoadProgress::Reset()
	{
		Vector<ResourceRequest> requests; // Before the lock: let go of once it is released
		std::scoped_lock        lock(_mutex);
		requests.Swap(_requests);
		_count = 0;
		_tracked = false;
	}

	/// @brief
	/// @param requests
	void ResourceLoadProgress::Track(Vector<ResourceRequest>&& requests)
	{
		std::scoped_lock lock(_mutex);
		_count = requests.Size();
		_requests = std::move(requests);
		_tracked = true;
	}

	/// @brief
	void ResourceLoadProgress::Finish()
	{
		Vector<ResourceRequest> requests; // Before the lock: let go of once it is released
		std::scoped_lock        lock(_mutex);
		requests.Swap(_requests);
	}
}
