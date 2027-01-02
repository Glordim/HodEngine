#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Memory/MallocAllocator.hpp"

#include <cstdlib>
#include <cstring>

namespace hod::inline core
{
	void* MallocAllocator::AllocateInternal(uint32_t Size, uint32_t alignment)
	{
#if PLATFORM_WINDOWS
		return _aligned_malloc(Size, alignment);
#else
		// Any size, std::aligned_alloc may refuse one that isn't a multiple of the alignment (macOS)
		void* allocation = nullptr;
		return posix_memalign(&allocation, alignment, Size) == 0 ? allocation : nullptr;
#endif
	}

	void* MallocAllocator::ReallocateInternal(void* ptr, uint32_t newSize, uint32_t alignment)
	{
		if (ptr == nullptr)
		{
			return Allocate(newSize, alignment);
		}

#if PLATFORM_WINDOWS
		return _aligned_realloc(ptr, newSize, alignment); // Its block's alignment: _aligned_malloc's
#else
		// std::realloc only keeps the alignment of std::max_align_t: once moved, a block aligned beyond may have to be moved again
		void* allocation = std::realloc(ptr, newSize);
		if (allocation == nullptr || reinterpret_cast<uintptr_t>(allocation) % alignment == 0)
		{
			return allocation;
		}

		void* alignedAllocation = AllocateInternal(newSize, alignment);
		if (alignedAllocation != nullptr)
		{
			std::memcpy(alignedAllocation, allocation, newSize);
		}
		std::free(allocation);
		return alignedAllocation;
#endif
	}

	bool MallocAllocator::ResizeInternal(void* /*ptr*/, uint32_t /*newSize*/, uint32_t /*alignment*/)
	{
		return false;
	}

	void MallocAllocator::FreeInternal(void* ptr)
	{
#if PLATFORM_WINDOWS
		return _aligned_free(ptr);
#else
		return std::free(ptr);
#endif
	}
}
