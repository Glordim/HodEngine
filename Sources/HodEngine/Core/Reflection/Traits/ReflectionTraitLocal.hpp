#pragma once
#include "HodEngine/Core/Export.hpp"
#include "HodEngine/Core/Reflection/ReflectionTrait.hpp"

namespace hod::inline core
{
	/// @brief A property each user sets for themself, not shared with the project: a project setting's is saved in a file of its own, not versioned
	/// (see ProjectSettingsManager). On an object, for all it has. A badge next to its name in the editor
	class HOD_CORE_API ReflectionTraitLocal : public ReflectionTrait
	{
		RTTI(ReflectionTraitLocal, ReflectionTrait)

	public:
		ReflectionTraitLocal() = default;
		ReflectionTraitLocal(const ReflectionTraitLocal& copy) = default;
		ReflectionTraitLocal(ReflectionTraitLocal&& move) = default;
		~ReflectionTraitLocal() override = default;

		ReflectionTraitLocal& operator=(const ReflectionTraitLocal& copy) = default;
		ReflectionTraitLocal& operator=(ReflectionTraitLocal&& move) = default;
	};
}
