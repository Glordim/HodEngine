#pragma once
#include "HodEngine/Core/Export.hpp"

#include "HodEngine/Core/Assert.hpp"
#include "HodEngine/Core/Math.hpp"
#include "HodEngine/Core/Memory/DefaultAllocator.hpp"

#include <cstdint>
#include <new>
#include <utility>

namespace hod::inline core
{
	/// @brief Objects of one type made and destroyed one by one, their memory in blocks: 4 objects, then twice as many each time up to 1024, a block
	/// allocated once the previous one is full (none while nothing is made). The slot of the object destroyed last is the next Create's; the memory
	/// is kept until the pool is destroyed, as a Vector keeps its capacity, its objects destroyed before it. An object's address never moves. For one
	/// thread at a time, as what owns it: a Document's nodes
	template<typename T>
	class ObjectPool
	{
	public:
		static constexpr uint32_t FirstBlockCapacity = 4;
		static constexpr uint32_t MaxBlockCapacity = 1024;

	public:
		explicit ObjectPool(Allocator& allocator = DefaultAllocator::GetInstance());
		ObjectPool(const ObjectPool&) = delete;
		ObjectPool(ObjectPool&&) = delete;
		~ObjectPool();

		ObjectPool& operator=(const ObjectPool&) = delete;
		ObjectPool& operator=(ObjectPool&&) = delete;

	public:
		/// @brief T constructed with the arguments in a free slot: the one destroyed last, otherwise the next one of the last block, otherwise a
		/// new block's first
		template<typename... Args>
		[[nodiscard]] T* Create(Args&&... arguments);
		/// @brief Its destructor, then its slot the next Create's; a null does nothing. One of this pool's objects only
		void Destroy(T* object);

		/// @brief The objects made and not destroyed
		uint32_t GetLiveCount() const;

	private:
		/// @brief Where an object is, or once it is destroyed the next free slot
		union Slot
		{
			Slot* _nextFree;
			alignas(T) unsigned char _storage[sizeof(T)];
		};

		/// @brief The start of a block, its slots after it
		struct BlockHeader
		{
			BlockHeader* _previous;
			uint32_t     _capacity;
		};

		static constexpr uint32_t SlotsOffset = (sizeof(BlockHeader) + alignof(Slot) - 1) / alignof(Slot) * alignof(Slot);
		static constexpr uint32_t BlockAlignment = alignof(Slot) > alignof(BlockHeader) ? alignof(Slot) : alignof(BlockHeader);

		static Slot* GetSlots(BlockHeader* block);

	private:
		Allocator&   _allocator;
		BlockHeader* _lastBlock = nullptr;
		uint32_t     _lastBlockUsed = 0; // Its slots given once at least, from its first
		Slot*        _firstFree = nullptr;
		uint32_t     _liveCount = 0;
	};

	template<typename T>
	ObjectPool<T>::ObjectPool(Allocator& allocator)
	: _allocator(allocator)
	{
	}

	template<typename T>
	ObjectPool<T>::~ObjectPool()
	{
		Assert(_liveCount == 0); // Its objects destroyed before it: which slots hold one isn't known here
		BlockHeader* block = _lastBlock;
		while (block != nullptr)
		{
			BlockHeader* previous = block->_previous;
			_allocator.Free(block);
			block = previous;
		}
	}

	template<typename T>
	template<typename... Args>
	T* ObjectPool<T>::Create(Args&&... arguments)
	{
		Slot* slot = _firstFree;
		if (slot != nullptr)
		{
			_firstFree = slot->_nextFree;
		}
		else
		{
			if (_lastBlock == nullptr || _lastBlockUsed == _lastBlock->_capacity)
			{
				const uint32_t capacity = (_lastBlock == nullptr) ? FirstBlockCapacity : Min(_lastBlock->_capacity * 2, MaxBlockCapacity);
				void*          memory = _allocator.Allocate(SlotsOffset + capacity * static_cast<uint32_t>(sizeof(Slot)), BlockAlignment);
				Assert(memory != nullptr);
				_lastBlock = ::new (memory) BlockHeader {_lastBlock, capacity};
				_lastBlockUsed = 0;
			}
			slot = GetSlots(_lastBlock) + _lastBlockUsed;
			++_lastBlockUsed;
		}
		T* object = ::new (static_cast<void*>(slot->_storage)) T(std::forward<Args>(arguments)...);
		++_liveCount;
		return object;
	}

	template<typename T>
	void ObjectPool<T>::Destroy(T* object)
	{
		if (object == nullptr)
		{
			return;
		}
		object->~T();
		Slot* slot = reinterpret_cast<Slot*>(object);
		slot->_nextFree = _firstFree;
		_firstFree = slot;
		--_liveCount;
	}

	template<typename T>
	uint32_t ObjectPool<T>::GetLiveCount() const
	{
		return _liveCount;
	}

	template<typename T>
	typename ObjectPool<T>::Slot* ObjectPool<T>::GetSlots(BlockHeader* block)
	{
		return reinterpret_cast<Slot*>(reinterpret_cast<unsigned char*>(block) + SlotsOffset);
	}
}
