#pragma once
#include "HodEngine/GameSystems/Export.hpp"
#include "HodEngine/GameSystems/Resource/ResourceHandle.hpp"

#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Reflection/Rtti.hpp>
#include <HodEngine/Core/UID.hpp>

namespace hod::inline gamesystems
{
	class Resource;

	/// @brief A reference to a resource by its asset's UID (serialized as it), loaded on its first GetResource through the ResourceManager.
	/// Not weak: once resolved, it keeps the resource loaded (a ResourceHandle) as long as it references it
	class HOD_GAME_SYSTEMS_API ResourceRefBase
	{
		REFLECTED_CLASS_NO_PARENT(ResourceRefBase)

	public:
		ResourceRefBase(ReflectionDescriptor* resourceDescriptor);
		ResourceRefBase(const ResourceRefBase& copy);
		virtual ~ResourceRefBase();

		ResourceRefBase& operator=(const ResourceRefBase& copy);

		bool operator==(const ResourceRefBase& other) const;

	public:
		/// @return Its resource, loaded on the first call then kept; null without a UID
		ResourceHandle<Resource> GetResource() const;
		const UID&               GetUid() const;
		const UID&               GetForSerialization() const;

		ReflectionDescriptor* GetResourceDescriptor() const;

		/// @brief The type of the data the referenced asset must hold (Asset::GetSubType: a data item's struct, a data table's
		/// rows), 0 for any: the asset pickers only offer those. DataItemRef<T> and DataTableRef<T> give their T
		virtual RttiType GetExpectedSubType() const;

		void SetUid(const UID& uid);

	private:
		ReflectionDescriptor* _resourceDescriptor = nullptr;

		UID                              _uid;
		mutable ResourceHandle<Resource> _handle;
	};

	/// @brief
	/// @tparam _Resource_
	template<typename _Resource_>
	class ResourceRef : public ResourceRefBase
	{
		REFLECTED_CLASS(ResourceRef<_Resource_>, ResourceRefBase)

	public:
		ResourceRef()
		: ResourceRefBase(&_Resource_::GetReflectionDescriptor())
		{
		}

		/// @brief
		~ResourceRef() {}

		/// @return Its resource, loaded on the first call then kept; null without a UID
		ResourceHandle<_Resource_> GetResource() const
		{
			return ResourceHandle<_Resource_>::StaticCast(ResourceRefBase::GetResource());
		}
	};

	template<typename _Resource_>
	void ResourceRef<_Resource_>::FillReflectionDescriptorUser([[maybe_unused]] ReflectionDescriptor& reflectionDescriptor)
	{}
}
