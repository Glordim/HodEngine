#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Weakable/WeakableAliveController.hpp"

namespace hod::inline core
{
	void WeakableAliveController::MarkAsDead()
	{
		_alive.store(false, std::memory_order_release);
	}

	bool WeakableAliveController::IsAlive() const
	{
		return _alive.load(std::memory_order_acquire);
	}
}
