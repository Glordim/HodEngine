#pragma once
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"

namespace hod::inline gamesystems
{
	/// @brief A reference to a resource that isn't loaded with what holds it, for what may be used later: big, rare, the next level... The loading of
	/// what holds it stops there. Serialized as a ResourceRef (its UID): a property can go from one to the other, its data kept.
	///
	/// Loaded by its first use (GetResource), which waits for it, then kept as long as it is referenced
	/// @tparam _Resource_
	template<typename _Resource_>
	class SoftResourceRef : public ResourceRefBase
	{
		REFLECTED_CLASS(SoftResourceRef<_Resource_>, ResourceRefBase)

	public:
		SoftResourceRef()
		: ResourceRefBase(&_Resource_::GetReflectionDescriptor())
		{
		}

		/// @brief
		~SoftResourceRef() {}

		bool IsMandatory() const override
		{
			return false;
		}

		/// @return Its resource, loaded here if it isn't yet (see IsLoaded); null without a UID, or if it can't be loaded
		ResourceHandle<_Resource_> GetResource() const
		{
			return ResourceHandle<_Resource_>::StaticCast(ResourceRefBase::GetResource());
		}
	};

	template<typename _Resource_>
	void SoftResourceRef<_Resource_>::FillReflectionDescriptorUser([[maybe_unused]] ReflectionDescriptor& reflectionDescriptor)
	{}
}
