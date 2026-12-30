#pragma once
#include "HodEngine/Core/Export.hpp"

#include "HodEngine/Core/Reflection/ReflectionTrait.hpp"
#include "HodEngine/Core/String.hpp"

#include <functional>
#include <string_view>

namespace hod::inline core
{
	/// @brief A text the editor shows greyed in a string property's field while it is empty, never its value (nothing is written): what to
	/// enter ("Enter a name"), an example ("com.studio.game"), or what empty gives:
	/// HOD_PROPERTY(_executableName)->AddTrait<ReflectionTraitPlaceholder>(&ProductSettings::GetExecutableName);
	/// Several owners edited together: shown if they all give the same
	class HOD_CORE_API ReflectionTraitPlaceholder : public ReflectionTrait
	{
		RTTI(ReflectionTraitPlaceholder, ReflectionTrait)

	public:
		using Getter = std::function<String(const void* owner)>;

	public:
		/// @param placeholder The same for every owner
		ReflectionTraitPlaceholder(std::string_view placeholder);
		/// @param getPlaceholder A method of the owner (the object having the property), called each time its field is drawn
		template<typename _Owner_>
		ReflectionTraitPlaceholder(String (_Owner_::*getPlaceholder)() const);
		ReflectionTraitPlaceholder(Getter getPlaceholder);

	public:
		/// @param owner The object having the property
		/// @return Empty: nothing shown
		String GetPlaceholder(const void* owner) const;

	private:
		Getter _getPlaceholder;
	};

	/// @brief
	/// @tparam _Owner_
	/// @param getPlaceholder
	template<typename _Owner_>
	ReflectionTraitPlaceholder::ReflectionTraitPlaceholder(String (_Owner_::*getPlaceholder)() const)
	: ReflectionTraitPlaceholder([getPlaceholder](const void* owner) { return (static_cast<const _Owner_*>(owner)->*getPlaceholder)(); })
	{
	}
}
