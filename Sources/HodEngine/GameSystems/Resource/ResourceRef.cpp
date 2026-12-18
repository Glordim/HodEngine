#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"

#include "HodEngine/GameSystems/Resource/Resource.hpp"
#include "HodEngine/GameSystems/Resource/ResourceManager.hpp"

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
	/// @return
	ResourceHandle<Resource> ResourceRefBase::GetResource() const
	{
		if (_uid == UID::INVALID_UID)
		{
			_handle.Reset();
		}
		else if (_handle == nullptr || _handle->GetUid() != _uid)
		{
			_handle = ResourceManager::GetInstance()->GetResource(*_resourceDescriptor, _uid);
		}
		return _handle;
	}

	/// @brief
	/// @return
	const UID& ResourceRefBase::GetUid() const
	{
		return _uid;
	}

	void ResourceRefBase::SetUid(const UID& uid)
	{
		_uid = uid;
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
