#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Weakable/Weakable.hpp"
#include "HodEngine/Core/Weakable/WeakableAliveController.hpp"

namespace hod::inline core
{
	Weakable::Weakable()
	: _aliveController(std::make_shared<WeakableAliveController>())
	{
	}

	Weakable::Weakable([[maybe_unused]] const Weakable& copy)
	: _aliveController(std::make_shared<WeakableAliveController>())
	{
	}

	Weakable& Weakable::operator=([[maybe_unused]] const Weakable& copy)
	{
		return *this;
	}

	Weakable::~Weakable()
	{
		_aliveController->MarkAsDead();
	}

	void Weakable::InvalidateWeakReferences()
	{
		_aliveController->MarkAsDead();
	}

	std::shared_ptr<WeakableAliveController> Weakable::GetAliveController() const
	{
		return _aliveController;
	}
}
