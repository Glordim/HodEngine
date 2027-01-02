#pragma once
#include "HodEngine/Core/Export.hpp"
#include "HodEngine/Core/Reflection/ReflectionTrait.hpp"

namespace hod::inline core
{
	/// @brief A type whose properties, objects, are shown in the editor as tabs, one for each (a build's platforms...)
	class HOD_CORE_API ReflectionTraitTabs : public ReflectionTrait
	{
		RTTI(ReflectionTraitTabs, ReflectionTrait)

	public:
		ReflectionTraitTabs() = default;
		ReflectionTraitTabs(const ReflectionTraitTabs& copy) = default;
		ReflectionTraitTabs(ReflectionTraitTabs&& move) = default;
		~ReflectionTraitTabs() override = default;

		ReflectionTraitTabs& operator=(const ReflectionTraitTabs& copy) = default;
		ReflectionTraitTabs& operator=(ReflectionTraitTabs&& move) = default;
	};
}
