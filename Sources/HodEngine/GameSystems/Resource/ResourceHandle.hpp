#pragma once
#include "HodEngine/GameSystems/Export.hpp"
#include "HodEngine/GameSystems/Resource/Resource.hpp"

#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace hod::inline gamesystems
{
	/// @brief A reference to a resource of the ResourceManager, counted: the resource stays loaded as long as a handle references it, released once
	/// the last one is gone (and kept for a while, see ResourceManager). Given by the manager (ResourceManager::GetResource, ResourceRef::GetResource),
	/// copied and let go of from any thread (a handle itself by one thread at a time). ResourceHandle<T> gives its resource as a T
	class HOD_GAME_SYSTEMS_API ResourceHandleBase
	{
		friend class ResourceManager;

	public:
		ResourceHandleBase() = default;
		ResourceHandleBase(std::nullptr_t) {}
		ResourceHandleBase(const ResourceHandleBase& other);
		ResourceHandleBase(ResourceHandleBase&& other) noexcept;
		~ResourceHandleBase();

		ResourceHandleBase& operator=(const ResourceHandleBase& other);
		ResourceHandleBase& operator=(ResourceHandleBase&& other) noexcept;

		/// @brief References nothing anymore: its resource released if it was the last handle of it
		void Reset();

		explicit operator bool() const;
		bool     operator==(const ResourceHandleBase& other) const;
		bool     operator==(std::nullptr_t) const;

	protected:
		Resource* GetResource() const;

	private:
		/// @brief One more handle of this resource: by the manager, locked
		explicit ResourceHandleBase(Resource& resource);

		/// @brief What may be the last handle of this resource is gone: decided under the manager's lock (see ResourceManager)
		static void Release(Resource& resource);

	private:
		Resource* _resource = nullptr;
	};

	/// @brief A ResourceHandleBase giving its resource as a _Resource_
	template<typename _Resource_>
	class ResourceHandle : public ResourceHandleBase
	{
	public:
		ResourceHandle() = default;
		ResourceHandle(std::nullptr_t) {}

		/// @brief A handle of a type deriving from it
		template<typename _Derived_>
		requires std::convertible_to<_Derived_*, _Resource_*>
		ResourceHandle(const ResourceHandle<_Derived_>& other)
		: ResourceHandleBase(other)
		{
		}

		template<typename _Derived_>
		requires std::convertible_to<_Derived_*, _Resource_*>
		ResourceHandle(ResourceHandle<_Derived_>&& other) noexcept
		: ResourceHandleBase(std::move(other))
		{
		}

		/// @brief The handle of a resource known to be a _Resource_, not checked (as a static_cast)
		static ResourceHandle StaticCast(const ResourceHandleBase& handle) { return ResourceHandle(handle); }
		static ResourceHandle StaticCast(ResourceHandleBase&& handle) { return ResourceHandle(std::move(handle)); }

		_Resource_* Get() const { return static_cast<_Resource_*>(GetResource()); }
		_Resource_* operator->() const { return Get(); }
		_Resource_& operator*() const { return *Get(); }

	private:
		explicit ResourceHandle(const ResourceHandleBase& handle)
		: ResourceHandleBase(handle)
		{
		}

		explicit ResourceHandle(ResourceHandleBase&& handle)
		: ResourceHandleBase(std::move(handle))
		{
		}
	};

	/// @brief
	/// @param resource
	inline ResourceHandleBase::ResourceHandleBase(Resource& resource)
	: _resource(&resource)
	{
		_resource->_handleCount.fetch_add(1, std::memory_order_relaxed);
	}

	/// @brief
	/// @param other
	inline ResourceHandleBase::ResourceHandleBase(const ResourceHandleBase& other)
	: _resource(other._resource)
	{
		if (_resource != nullptr)
		{
			_resource->_handleCount.fetch_add(1, std::memory_order_relaxed); // Not the first one: other references it
		}
	}

	/// @brief
	/// @param other
	inline ResourceHandleBase::ResourceHandleBase(ResourceHandleBase&& other) noexcept
	: _resource(other._resource)
	{
		other._resource = nullptr;
	}

	/// @brief
	inline ResourceHandleBase::~ResourceHandleBase()
	{
		Reset();
	}

	/// @brief
	/// @param other
	/// @return
	inline ResourceHandleBase& ResourceHandleBase::operator=(const ResourceHandleBase& other)
	{
		Resource* resource = other._resource;
		if (resource != nullptr)
		{
			resource->_handleCount.fetch_add(1, std::memory_order_relaxed);
		}
		Reset();
		_resource = resource;
		return *this;
	}

	/// @brief
	/// @param other
	/// @return
	inline ResourceHandleBase& ResourceHandleBase::operator=(ResourceHandleBase&& other) noexcept
	{
		if (this != &other)
		{
			Reset();
			_resource = other._resource;
			other._resource = nullptr;
		}
		return *this;
	}

	/// @brief
	inline void ResourceHandleBase::Reset()
	{
		Resource* resource = _resource;
		if (resource == nullptr)
		{
			return;
		}
		_resource = nullptr;

		uint32_t count = resource->_handleCount.load(std::memory_order_relaxed);
		while (count > 1)
		{
			if (resource->_handleCount.compare_exchange_weak(count, count - 1, std::memory_order_release, std::memory_order_relaxed))
			{
				return; // Not the last one
			}
		}
		Release(*resource); // The last one, unless another is made meanwhile
	}

	/// @brief
	inline ResourceHandleBase::operator bool() const
	{
		return _resource != nullptr;
	}

	/// @brief
	/// @param other
	/// @return
	inline bool ResourceHandleBase::operator==(const ResourceHandleBase& other) const
	{
		return _resource == other._resource;
	}

	/// @brief
	/// @return
	inline bool ResourceHandleBase::operator==(std::nullptr_t) const
	{
		return _resource == nullptr;
	}

	/// @brief
	/// @return
	inline Resource* ResourceHandleBase::GetResource() const
	{
		return _resource;
	}
}
