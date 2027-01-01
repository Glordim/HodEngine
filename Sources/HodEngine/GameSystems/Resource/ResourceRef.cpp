#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"

#include "HodEngine/GameSystems/Resource/Resource.hpp"
#include "HodEngine/GameSystems/Resource/ResourceLoadProgress.hpp"
#include "HodEngine/GameSystems/Resource/ResourceManager.hpp"

#include <HodEngine/Core/Document/DocumentNode.hpp>
#include <HodEngine/Core/Reflection/Properties/ReflectionPropertyArray.hpp>
#include <HodEngine/Core/Reflection/Properties/ReflectionPropertyObject.hpp>
#include <HodEngine/Core/Reflection/ReflectionDescriptor.hpp>

#include <string_view>

namespace hod::inline gamesystems
{
	namespace
	{
		/// @brief Written as UID::ToString writes it: 8-4-4-4-12 hexadecimal digits. Checked before UID::FromString, which logs an error otherwise
		bool IsUidString(std::string_view string)
		{
			if (string.size() != 36)
			{
				return false;
			}
			for (size_t index = 0; index < string.size(); ++index)
			{
				const char character = string[index];
				if (index == 8 || index == 13 || index == 18 || index == 23)
				{
					if (character != '-')
					{
						return false;
					}
				}
				else if ((character >= '0' && character <= '9') == false && (character >= 'a' && character <= 'f') == false &&
				         (character >= 'A' && character <= 'F') == false)
				{
					return false;
				}
			}
			return true;
		}

		/// @brief A UID as Serializer writes it: an object of exactly _low and _high, two integers of a uint64_t (not a floating point that is one)
		bool ReadUidObject(const DocumentNode& node, UID& uid)
		{
			const DocumentNode* first = node.GetFirstChild();
			const DocumentNode* second = (first != nullptr) ? first->GetNextSibling() : nullptr;
			if (second == nullptr || second->GetNextSibling() != nullptr)
			{
				return false;
			}
			const DocumentNode* low = node.GetChild("_low");
			const DocumentNode* high = node.GetChild("_high");
			uint64_t            lowValue = 0;
			uint64_t            highValue = 0;
			if (low == nullptr || high == nullptr || low->GetType() != DocumentNode::Type::Integer || high->GetType() != DocumentNode::Type::Integer ||
			    low->TryGet(lowValue) == false || high->TryGet(highValue) == false)
			{
				return false;
			}
			uid = UID(lowValue, highValue);
			return true;
		}
	}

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
		_request = copy._request;
		_resourceDescriptor = copy._resourceDescriptor;
	}

	/// @brief
	ResourceRefBase::~ResourceRefBase() {}

	/// @brief
	/// @param pointer
	ResourceRefBase& ResourceRefBase::operator=(const ResourceRefBase& copy)
	{
		_uid = copy._uid;
		_request = copy._request;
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
	/// @param references
	/// @param filter
	void ResourceRefBase::CollectReferences(const ReflectionDescriptor& reflectionDescriptor, void* instance, Vector<const ResourceRefBase*>& references,
	                                        ReferenceFilter filter)
	{
		if (reflectionDescriptor.IsCompatible(ResourceRefBase::GetReflectionDescriptor()))
		{
			const ResourceRefBase* resourceRef = static_cast<const ResourceRefBase*>(instance);
			if (filter == ReferenceFilter::All || resourceRef->IsMandatory())
			{
				references.PushBack(resourceRef);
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
					CollectReferences(*objectProperty->GetReflectionDescriptor(), objectProperty->GetInstance(instance), references, filter);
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
						CollectReferences(*elementDescriptor, arrayProperty->GetValue<void*>(instance, index), references, filter);
					}
				}
			}
		}
	}

	/// @brief
	/// @param documentNode
	/// @param uids
	void ResourceRefBase::CollectUids(const DocumentNode& documentNode, Vector<UID>& uids)
	{
		if (documentNode.GetType() == DocumentNode::Type::String)
		{
			const String& string = documentNode.GetString();
			if (IsUidString(std::string_view(string.CStr(), string.Length())))
			{
				const UID uid = UID::FromString(string.CStr());
				if (uid.IsValid())
				{
					uids.PushBack(uid);
				}
			}
			return;
		}
		if (documentNode.GetType() != DocumentNode::Type::Object && documentNode.GetType() != DocumentNode::Type::Array)
		{
			return;
		}

		UID uid;
		if (documentNode.GetType() == DocumentNode::Type::Object && ReadUidObject(documentNode, uid))
		{
			if (uid.IsValid())
			{
				uids.PushBack(uid);
			}
			return;
		}
		for (const DocumentNode* child = documentNode.GetFirstChild(); child != nullptr; child = child->GetNextSibling())
		{
			CollectUids(*child, uids);
		}
	}

	/// @brief
	/// @param references
	/// @param priority
	/// @param progress
	void ResourceRefBase::LoadMandatory(const Vector<const ResourceRefBase*>& references, ResourceRequest::Priority priority, ResourceLoadProgress* progress)
	{
		if (progress != nullptr)
		{
			// All asked for, the first one too, then followed through their requests: whatever the thread loading each one, even while this one
			// loads another
			Vector<ResourceRequest> requests;
			requests.Reserve(references.Size());
			for (const ResourceRefBase* reference : references)
			{
				reference->Request(priority);
				requests.PushBack(reference->_request);
			}
			progress->Track(std::move(requests));
		}
		else if (references.Empty() == false)
		{
			// All asked for but the first one, which this thread loads at once: no job pushed for it
			for (uint32_t index = 1; index < references.Size(); ++index)
			{
				references[index]->Request(priority);
			}
			references[0]->GetResource();
		}

		// What no thread has started, by this one, then what the others are loading
		for (const ResourceRefBase* reference : references)
		{
			if (reference->_request.IsQueued())
			{
				reference->WaitForRequest();
			}
		}
		for (const ResourceRefBase* reference : references)
		{
			reference->WaitForRequest();
		}

		if (progress != nullptr)
		{
			progress->Finish();
		}
	}

	/// @brief
	/// @param reflectionDescriptor
	/// @param instance
	void ResourceRefBase::LoadMandatory(const ReflectionDescriptor& reflectionDescriptor, void* instance)
	{
		Vector<const ResourceRefBase*> references;
		CollectReferences(reflectionDescriptor, instance, references, ReferenceFilter::Mandatory);
		LoadMandatory(references);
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
			LetGo();
			return nullptr;
		}

		if (_request.IsFor(_uid) == false || _request.HasFailed()) // Failed: maybe there now
		{
			ResourceManager* resourceManager = ResourceManager::GetInstance();
			_request = (resourceManager != nullptr) ? resourceManager->Load(*_resourceDescriptor, _uid) : ResourceRequest(); // None: a tool only reading the UIDs
			return _request.Get();
		}
		return _request.Wait();
	}

	/// @brief The UID may have been written since it was loaded (deserialized)
	/// @return
	bool ResourceRefBase::IsLoaded() const
	{
		return _request.IsFor(_uid) && _request.IsLoaded();
	}

	/// @brief
	/// @return
	bool ResourceRefBase::IsLoading() const
	{
		return _request.IsFor(_uid) && _request.IsLoaded() == false && _request.HasFailed() == false;
	}

	/// @brief
	/// @param priority
	void ResourceRefBase::Request(ResourceRequest::Priority priority) const
	{
		ResourceManager* resourceManager = ResourceManager::GetInstance();
		if (_uid == UID::INVALID_UID || resourceManager == nullptr)
		{
			LetGo();
		}
		else if (IsLoaded() == false)
		{
			_request = resourceManager->Request(*_resourceDescriptor, _uid, priority);
		}
	}

	/// @brief
	void ResourceRefBase::WaitForRequest() const
	{
		if (IsLoading() && _request.Wait() == nullptr && IsLoading())
		{
			LetGo(); // They would keep each other
		}
	}

	/// @brief
	void ResourceRefBase::LetGo() const
	{
		_request = ResourceRequest();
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
		else if (_request.IsFor(_uid) == false)
		{
			LetGo(); // The previous one's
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
