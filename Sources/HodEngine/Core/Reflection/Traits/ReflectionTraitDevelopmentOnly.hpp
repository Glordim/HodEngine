#pragma once
#include "HodEngine/Core/Export.hpp"
#include "HodEngine/Core/Reflection/ReflectionTrait.hpp"

namespace hod::inline core
{
	/// @brief A property only a Development build uses, Shipping ignoring it: a badge next to its name in the editor
	class HOD_CORE_API ReflectionTraitDevelopmentOnly : public ReflectionTrait
	{
		RTTI(ReflectionTraitDevelopmentOnly, ReflectionTrait)

	public:
		ReflectionTraitDevelopmentOnly() = default;
		ReflectionTraitDevelopmentOnly(const ReflectionTraitDevelopmentOnly& copy) = default;
		ReflectionTraitDevelopmentOnly(ReflectionTraitDevelopmentOnly&& move) = default;
		~ReflectionTraitDevelopmentOnly() override = default;

		ReflectionTraitDevelopmentOnly& operator=(const ReflectionTraitDevelopmentOnly& copy) = default;
		ReflectionTraitDevelopmentOnly& operator=(ReflectionTraitDevelopmentOnly&& move) = default;
	};
}
