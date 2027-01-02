#include <gtest/gtest.h>

#include <HodEngine/Core/Memory/MallocAllocator.hpp>

#include <cstdint>
#include <cstring>

namespace hod
{
	namespace
	{
		constexpr uint32_t BlockCount = 32;

		bool IsAligned(const void* ptr, uint32_t alignment)
		{
			return reinterpret_cast<uintptr_t>(ptr) % alignment == 0;
		}

		/// @brief The size bytes of ptr all value
		bool IsFilledWith(const void* ptr, uint8_t value, uint32_t size)
		{
			const uint8_t* bytes = static_cast<const uint8_t*>(ptr);
			for (uint32_t index = 0; index < size; ++index)
			{
				if (bytes[index] != value)
				{
					return false;
				}
			}
			return true;
		}
	}

	// The sizes: not multiples of the alignment too
	TEST(MallocAllocator, AllocateAligned)
	{
		MallocAllocator allocator;
		for (uint32_t alignment = 1; alignment <= 4096; alignment *= 2)
		{
			for (uint32_t size : {1u, 24u, 100u, 4097u})
			{
				void* block = allocator.Allocate(size, alignment);
				ASSERT_NE(block, nullptr) << "size " << size << ", alignment " << alignment;
				EXPECT_TRUE(IsAligned(block, alignment)) << "size " << size << ", alignment " << alignment;
				std::memset(block, 0x5A, size);
				allocator.Free(block);
			}
		}
	}

	// Several blocks grown in turn: they can't all grow in place, the ones moved keep their alignment and their content
	TEST(MallocAllocator, ReallocateKeepsAlignmentAndContent)
	{
		MallocAllocator allocator;
		for (uint32_t alignment = 16; alignment <= 256; alignment *= 2)
		{
			void*    blocks[BlockCount];
			uint32_t size = 24;
			for (uint32_t index = 0; index < BlockCount; ++index)
			{
				blocks[index] = allocator.Allocate(size, alignment);
				ASSERT_NE(blocks[index], nullptr);
				std::memset(blocks[index], static_cast<int>(index + 1), size);
			}

			for (uint32_t newSize : {100u, 1000u, 5001u, 40u})
			{
				for (uint32_t index = 0; index < BlockCount; ++index)
				{
					const uint8_t value = static_cast<uint8_t>(index + 1);
					blocks[index] = allocator.Reallocate(blocks[index], newSize, alignment);
					ASSERT_NE(blocks[index], nullptr);
					EXPECT_TRUE(IsAligned(blocks[index], alignment)) << "size " << newSize << ", alignment " << alignment;
					EXPECT_TRUE(IsFilledWith(blocks[index], value, size < newSize ? size : newSize)) << "size " << newSize << ", alignment " << alignment;
					std::memset(blocks[index], value, newSize);
				}
				size = newSize;
			}

			for (void* block : blocks)
			{
				allocator.Free(block);
			}
		}
	}

	TEST(MallocAllocator, ReallocateNullAllocates)
	{
		MallocAllocator allocator;
		void*           block = allocator.Reallocate(nullptr, 100, 64);
		ASSERT_NE(block, nullptr);
		EXPECT_TRUE(IsAligned(block, 64));
		allocator.Free(block);
	}
}
