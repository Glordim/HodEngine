#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitPlaceholder.hpp"

namespace hod::inline core
{
	/// @brief
	/// @param placeholder
	ReflectionTraitPlaceholder::ReflectionTraitPlaceholder(std::string_view placeholder)
	: ReflectionTraitPlaceholder([text = String(placeholder)](const void*) { return text; })
	{
	}

	/// @brief
	/// @param getPlaceholder
	ReflectionTraitPlaceholder::ReflectionTraitPlaceholder(Getter getPlaceholder)
	: ReflectionTrait()
	, _getPlaceholder(std::move(getPlaceholder))
	{
	}

	/// @brief
	/// @param owner
	/// @return
	String ReflectionTraitPlaceholder::GetPlaceholder(const void* owner) const
	{
		return _getPlaceholder(owner);
	}
}
