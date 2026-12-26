#pragma once
#include "HodEngine/GameSystems/Export.hpp"
#include "HodEngine/GameSystems/Resource/ResourceHandle.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRequest.hpp"

#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Reflection/Rtti.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <cstdint>

namespace hod::inline core
{
	class DocumentNode;
}

namespace hod::inline gamesystems
{
	class ResourceLoadProgress;

	/// @brief Which references ResourceRefBase::CollectReferences adds
	enum class ReferenceFilter : uint8_t
	{
		Mandatory, // The ResourceRef: loaded with what holds them (see ResourceRefBase::LoadMandatory)
		All,       // The SoftResourceRef too: what it may need at all (the dependencies of a resource, as a cooker lists them)
	};

	/// @brief A reference to a resource by its asset's UID (serialized as it): mandatory (ResourceRef) or not (SoftResourceRef).
	/// Not weak: once resolved, it keeps the resource loaded (as a ResourceHandle does) as long as it references it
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
		/// @brief Adds the references among the properties of an instance: its own, its arrays' and those of the objects it holds. Nothing loaded: each one's
		/// kind is its IsMandatory
		/// @param filter Mandatory: for who reads what holds references (a scene, a prefab, a UI canvas, a data item, a data table), once it is all read,
		/// then loaded together (LoadMandatory). All: the soft ones too, what it may need at all
		static void CollectReferences(const ReflectionDescriptor& reflectionDescriptor, void* instance, Vector<const ResourceRefBase*>& references,
		                              ReferenceFilter filter);
		/// @brief Adds each UID written in a document, nothing deserialized: the references as they are serialized (an object of _low and _high: a
		/// ResourceRef, a SoftResourceRef, a UID property) and the UIDs written as strings (a UI prefab instance's prefab). Their kind isn't known:
		/// both references are written the same
		static void CollectUids(const DocumentNode& documentNode, Vector<UID>& uids);
		/// @brief Loads the resources of these references and waits for them: asked for all at once, loaded in their order by this thread and the loading ones
		/// @param priority Of what isn't loaded by this thread: Preloaded for what is prepared ahead (ScenePreload)
		/// @param progress Follows them as they are there, whatever the thread loading each one, read by another thread meanwhile (a loading screen)
		static void LoadMandatory(const Vector<const ResourceRefBase*>& references, ResourceRequest::Priority priority = ResourceRequest::Priority::Needed,
		                          ResourceLoadProgress* progress = nullptr);
		/// @brief Those of this instance
		static void LoadMandatory(const ReflectionDescriptor& reflectionDescriptor, void* instance);

		/// @brief Loaded with what holds it (see LoadMandatory) and as soon as it is set (SetUid)
		virtual bool IsMandatory() const;

		/// @return Its resource, loaded if it isn't yet, then kept; null without a UID
		ResourceHandle<Resource> GetResource() const;
		/// @return Whether it has its resource: GetResource has nothing to load
		bool                     IsLoaded() const;
		/// @return Whether its resource is asked for and not there yet (see SoftResourceRef::Preload). false doesn't mean loaded (see IsLoaded): never asked
		/// for, let go of or failed too
		bool                     IsLoading() const;

		const UID& GetUid() const;
		const UID& GetForSerialization() const;

		ReflectionDescriptor* GetResourceDescriptor() const;

		/// @brief The type of the data the referenced asset must hold (Asset::GetSubType: a data item's struct, a data table's
		/// rows), 0 for any: the asset pickers only offer those. DataItemRef<T> and DataTableRef<T> give their T
		virtual RttiType GetExpectedSubType() const;

		void SetUid(const UID& uid);

	protected:
		/// @brief Asks for its resource, if it isn't already, without waiting
		void Request(ResourceRequest::Priority priority) const;
		/// @brief Waits for what was asked for, loading it here if no thread has started to. Wanted by its own loading: left out
		void WaitForRequest() const;
		/// @brief Doesn't keep its resource anymore, still referenced
		void LetGo() const;

	private:
		ReflectionDescriptor* _resourceDescriptor = nullptr;

		UID                     _uid;
		mutable ResourceRequest _request; // For the resource of _uid, unless it was written since (deserialized)
	};

	/// @brief A mandatory reference: its resource is loaded with what holds it (a scene, a prefab, a UI canvas, a data item, a data table; the resources it
	/// references itself with it), there when it is used. For what is needed to show it, and what is used later but can't wait then (the sound of a jump).
	///
	/// What is big and rare, or not sure to be used, is a SoftResourceRef. So is one of the references of a cycle (a prefab spawning itself): loading
	/// one would load the other, endlessly
	/// @tparam _Resource_
	template<typename _Resource_>
	class ResourceRef : public ResourceRefBase
	{
		REFLECTED_CLASS(ResourceRef<_Resource_>, ResourceRefBase)

	public:
		ResourceRef()
		: ResourceRefBase(&_Resource_::GetReflectionDescriptor())
		{
			static_assert(_Resource_::SoftReferenceOnly == false, "ResourceRef<T>: T can't be loaded with what references it, use a SoftResourceRef<T>");
		}

		/// @brief
		~ResourceRef() {}

		/// @return Its resource; null without a UID, or if it can't be loaded
		ResourceHandle<_Resource_> GetResource() const
		{
			return ResourceHandle<_Resource_>::StaticCast(ResourceRefBase::GetResource());
		}
	};

	template<typename _Resource_>
	void ResourceRef<_Resource_>::FillReflectionDescriptorUser([[maybe_unused]] ReflectionDescriptor& reflectionDescriptor)
	{}
}
