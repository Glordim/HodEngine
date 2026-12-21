#pragma once
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"

namespace hod::inline gamesystems
{
	/// @brief A reference to a resource that isn't loaded with what holds it, for what may be used later: big, rare, the next level... The loading of
	/// what holds it stops there. Serialized as a ResourceRef (its UID): a property can go from one to the other, its data kept.
	///
	/// Loaded by its first use (GetResource), which waits for it, unless it is preloaded: asked for in advance (Preload), it is loaded, with what it
	/// references itself, while the game goes on, used once it is there:
	///
	///     _bossPrefab.Preload();                             // The player gets close
	///     if (_bossPrefab.IsLoaded())                        // Later, in the updates
	///         GetScene()->Instantiate(_bossPrefab);          // Not loaded, it would wait for it
	///     _bossPrefab.Release();                             // Not needed anymore
	///
	/// IsLoaded stays false if it can't be loaded (an error was given): what must not stay stuck then, a loading screen, waits while IsLoading instead.
	///
	/// Once loaded, kept as long as it is referenced, or until it is let go of (Release)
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

		/// @brief Asks for its resource, loaded by another thread: see IsLoading, IsLoaded. Nothing to do if it is loaded or asked for already
		void Preload() const
		{
			Request(ResourceRequest::Priority::Preloaded);
		}

		/// @brief Lets go of its resource, still referenced: loaded again when used. Being preloaded: canceled, unless it is loading already. The resource
		/// goes once nobody else has it (an instance of a prefab has its prefab)
		void Release() const
		{
			LetGo();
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
