#pragma once
#include "HodEngine/Core/Export.hpp"

#include <atomic>

namespace hod::inline core
{
	/// @brief Whether its object is there, for the references to it (WeakPtr): told dead by one thread, seen by the others (its object
	/// deleted by another thread than the ones reading them, see Weakable::InvalidateWeakReferences)
	class HOD_CORE_API WeakableAliveController
	{
	public:
		void MarkAsDead();
		bool IsAlive() const;

	private:
		std::atomic<bool> _alive = true;
	};
}
