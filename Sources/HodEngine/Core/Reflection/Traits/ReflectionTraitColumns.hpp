#pragma once
#include "HodEngine/Core/Export.hpp"
#include "HodEngine/Core/Reflection/ReflectionTrait.hpp"

namespace hod::inline core
{
	/// @brief An object property shown in the editor as a table, for objects to compare: each of its own properties, objects too, is a column (a
	/// build's configs...), each of theirs a row, the same name in several on one row, a dash in the column of an object without it
	class HOD_CORE_API ReflectionTraitColumns : public ReflectionTrait
	{
		RTTI(ReflectionTraitColumns, ReflectionTrait)

	public:
		ReflectionTraitColumns() = default;
		ReflectionTraitColumns(const ReflectionTraitColumns& copy) = default;
		ReflectionTraitColumns(ReflectionTraitColumns&& move) = default;
		~ReflectionTraitColumns() override = default;

		ReflectionTraitColumns& operator=(const ReflectionTraitColumns& copy) = default;
		ReflectionTraitColumns& operator=(ReflectionTraitColumns&& move) = default;
	};
}
