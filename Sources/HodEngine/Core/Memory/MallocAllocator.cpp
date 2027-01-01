#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Memory/MallocAllocator.hpp"

#include <cstdlib>
#if PLATFORM_ANDROID
	#include <malloc.h>
#endif

namespace hod::inline core
{
	void* MallocAllocator::AllocateInternal(uint32_t Size, uint32_t alignment)
	{
#if PLATFORM_WINDOWS
		return _aligned_malloc(Size, alignment);
#elif PLATFORM_ANDROID
		return memalign(alignment, Size);
#else
		return std::aligned_alloc(alignment, Size);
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
		return std::realloc(ptr, newSize);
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
