#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"

#include "HodEngine/GameSystems/Resource/Resource.hpp"
#include "HodEngine/GameSystems/Resource/ResourceManager.hpp"

#include <HodEngine/Core/Reflection/Properties/ReflectionPropertyArray.hpp>
#include <HodEngine/Core/Reflection/Properties/ReflectionPropertyObject.hpp>
#include <HodEngine/Core/Reflection/ReflectionDescriptor.hpp>

namespace hod::inline gamesystems
{
	DESCRIBE_REFLECTED_CLASS(ResourceRefBase)
	{
		HOD_PROPERTY(_uid);
	}

	/// @brief
	/// @param pointer
	ResourceRefBase::ResourceRefBase(ReflectionDescriptor* resourceDescriptor)
	: _resourceDescriptor(resourceDescriptor)
	, _uid(UID::INVALID_UID)
	{
	}

	ResourceRefBase::ResourceRefBase(const ResourceRefBase& copy)
	{
		_uid = copy._uid;
		_handle = copy._handle;
		_resourceDescriptor = copy._resourceDescriptor;
	}

	/// @brief
	ResourceRefBase::~ResourceRefBase() {}

	/// @brief
	/// @param pointer
	ResourceRefBase& ResourceRefBase::operator=(const ResourceRefBase& copy)
	{
		_uid = copy._uid;
		_handle = copy._handle;
		_resourceDescriptor = copy._resourceDescriptor;
		return *this;
	}

	/// @brief
	/// @param other
	/// @return
	bool ResourceRefBase::operator==(const ResourceRefBase& other) const
	{
		return _uid == other._uid;
	}

	/// @brief
	/// @param reflectionDescriptor
	/// @param instance
	void ResourceRefBase::LoadMandatory(const ReflectionDescriptor& reflectionDescriptor, void* instance)
	{
		if (reflectionDescriptor.IsCompatible(ResourceRefBase::GetReflectionDescriptor()))
		{
			const ResourceRefBase* resourceRef = static_cast<const ResourceRefBase*>(instance);
			if (resourceRef->IsMandatory())
			{
				resourceRef->GetResource();
			}
			return;
		}

		for (const ReflectionDescriptor* descriptor = &reflectionDescriptor; descriptor != nullptr; descriptor = descriptor->GetParent())
		{
			for (const ReflectionProperty* property : descriptor->GetProperties())
			{
				if (property->GetRttiType() == ReflectionPropertyObject::GetRttiTypeStatic())
				{
					const ReflectionPropertyObject* objectProperty = static_cast<const ReflectionPropertyObject*>(property);
					LoadMandatory(*objectProperty->GetReflectionDescriptor(), objectProperty->GetInstance(instance));
				}
				else if (property->GetRttiType() == ReflectionPropertyArray::GetRttiTypeStatic())
				{
					const ReflectionPropertyArray* arrayProperty = static_cast<const ReflectionPropertyArray*>(property);
					const ReflectionDescriptor*    elementDescriptor = arrayProperty->GetElementReflectionDescriptor();
					if (elementDescriptor == nullptr)
					{
						continue; // Of variables
					}
					const uint32_t elementCount = arrayProperty->GetElementCount(instance);
					for (uint32_t index = 0; index < elementCount; ++index)
					{
						LoadMandatory(*elementDescriptor, arrayProperty->GetValue<void*>(instance, index));
					}
				}
			}
		}
	}

	/// @brief
	/// @return
	bool ResourceRefBase::IsMandatory() const
	{
		return true;
	}

	/// @brief
	/// @return
	ResourceHandle<Resource> ResourceRefBase::GetResource() const
	{
		if (_uid == UID::INVALID_UID)
		{
			_handle.Reset();
		}
		else if (IsLoaded() == false)
		{
			ResourceManager* resourceManager = ResourceManager::GetInstance();
			_handle = (resourceManager != nullptr) ? resourceManager->GetResource(*_resourceDescriptor, _uid) : nullptr; // None: a tool only reading the UIDs
		}
		return _handle;
	}

	/// @brief The UID may have been written since it was loaded (deserialized)
	/// @return
	bool ResourceRefBase::IsLoaded() const
	{
		return _handle != nullptr && _handle->GetUid() == _uid;
	}

	/// @brief
	/// @return
	const UID& ResourceRefBase::GetUid() const
	{
		return _uid;
	}

	/// @brief
	/// @param uid
	void ResourceRefBase::SetUid(const UID& uid)
	{
		_uid = uid;
		if (IsMandatory())
		{
			GetResource();
		}
		else if (IsLoaded() == false)
		{
			_handle.Reset(); // The previous one's
		}
	}

	ReflectionDescriptor* ResourceRefBase::GetResourceDescriptor() const
	{
		return _resourceDescriptor;
	}

	/// @brief
	RttiType ResourceRefBase::GetExpectedSubType() const
	{
		return 0;
	}
}
