#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/GameSystems/Job/BackgroundJob.hpp"

namespace hod::inline gamesystems
{
	/// @brief
	/// @return
	BackgroundJob::State BackgroundJob::GetState() const
	{
		return _state.load(std::memory_order_acquire);
	}

	/// @brief
	/// @return
	BackgroundJob::Priority BackgroundJob::GetPriority() const
	{
		return _priority.load(std::memory_order_relaxed);
	}

	/// @brief
	/// @param autoDelete
	void BackgroundJob::SetAutoDelete(bool autoDelete)
	{
		_autoDelete = autoDelete;
	}
}
