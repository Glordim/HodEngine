#include <gtest/gtest.h>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Memory/ObjectPool.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <cstdint>

namespace hod
{
	namespace
	{
		/// @brief Counts its living instances
		struct Counted
		{
			static inline int _alive = 0;

			explicit Counted(int value)
			: _value(value)
			{
				++_alive;
			}

			~Counted()
			{
				--_alive;
			}

			int _value;
		};

		struct alignas(64) OverAligned
		{
			char _byte = 0;
		};

		/// @brief The default allocator's, its blocks counted
		class CountingAllocator : public Allocator
		{
		public:
			uint32_t _allocations = 0;
			uint32_t _frees = 0;

		protected:
			void* AllocateInternal(uint32_t size, uint32_t alignment) override
			{
				++_allocations;
				return DefaultAllocator::GetInstance().Allocate(size, alignment);
			}

			void* ReallocateInternal(void* /*ptr*/, uint32_t /*newSize*/, uint32_t /*alignment*/) override
			{
				return nullptr;
			}

			bool ResizeInternal(void* /*ptr*/, uint32_t /*newSize*/, uint32_t /*alignment*/) override
			{
				return false;
			}

			void FreeInternal(void* ptr) override
			{
				++_frees;
				DefaultAllocator::GetInstance().Free(ptr);
			}
		};

		uintptr_t AddressOf(const void* object)
		{
			return reinterpret_cast<uintptr_t>(object);
		}
	}

	// An object made with its arguments, destroyed with its destructor, its slot the next Create's
	TEST(ObjectPool, DestroyedSlotTakenAgain)
	{
		ObjectPool<Counted> pool;
		Counted*            first = pool.Create(1);
		Counted*            second = pool.Create(2);
		EXPECT_EQ(Counted::_alive, 2);
		EXPECT_EQ(pool.GetLiveCount(), 2u);
		EXPECT_EQ(first->_value, 1);
		EXPECT_EQ(second->_value, 2);

		pool.Destroy(first);
		EXPECT_EQ(Counted::_alive, 1);
		EXPECT_EQ(pool.GetLiveCount(), 1u);
		Counted* third = pool.Create(3);
		EXPECT_EQ(third, first); // The slot destroyed last
		EXPECT_EQ(third->_value, 3);

		pool.Destroy(second);
		pool.Destroy(third);
		pool.Destroy(nullptr);
		EXPECT_EQ(Counted::_alive, 0);
		EXPECT_EQ(pool.GetLiveCount(), 0u);
	}

	// Blocks of 4, then twice as many up to 1024, each allocated once the previous one is full, none before the first Create; a slot taken again
	// allocates nothing; the blocks freed with the pool
	TEST(ObjectPool, BlocksOf4To1024)
	{
		CountingAllocator allocator;
		{
			ObjectPool<Counted> pool(allocator);
			EXPECT_EQ(allocator._allocations, 0u);

			Vector<Counted*> objects;
			auto             createUpTo = [&](uint32_t count)
			{
				while (objects.Size() < count)
				{
					objects.PushBack(pool.Create(static_cast<int>(objects.Size())));
				}
				return allocator._allocations;
			};
			EXPECT_EQ(createUpTo(4), 1u);
			EXPECT_EQ(createUpTo(5), 2u);
			EXPECT_EQ(createUpTo(12), 2u); // 4 + 8
			EXPECT_EQ(createUpTo(13), 3u);
			EXPECT_EQ(createUpTo(2044), 9u); // 4 + 8 + ... + 1024
			EXPECT_EQ(createUpTo(2045), 10u);
			EXPECT_EQ(createUpTo(2044 + 1024), 10u); // 1024 at most
			EXPECT_EQ(createUpTo(2044 + 1025), 11u);

			pool.Destroy(objects[100]);
			objects[100] = pool.Create(100);
			EXPECT_EQ(allocator._allocations, 11u);

			for (uint32_t index = 0; index < objects.Size(); ++index)
			{
				EXPECT_EQ(objects[index]->_value, static_cast<int>(index)); // Never moved
				pool.Destroy(objects[index]);
			}
			EXPECT_EQ(allocator._frees, 0u); // Kept until the pool goes
		}
		EXPECT_EQ(allocator._frees, allocator._allocations);
		EXPECT_EQ(Counted::_alive, 0);
	}

	// The objects of a block one after the other
	TEST(ObjectPool, ABlockContiguous)
	{
		ObjectPool<Counted> pool;
		Counted*            objects[12];
		for (Counted*& object : objects)
		{
			object = pool.Create(0);
		}
		const uintptr_t stride = AddressOf(objects[1]) - AddressOf(objects[0]);
		EXPECT_GE(stride, sizeof(Counted));
		for (uint32_t index = 1; index < 4; ++index) // The first block
		{
			EXPECT_EQ(AddressOf(objects[index]) - AddressOf(objects[index - 1]), stride);
		}
		for (uint32_t index = 5; index < 12; ++index) // The second one
		{
			EXPECT_EQ(AddressOf(objects[index]) - AddressOf(objects[index - 1]), stride);
		}
		for (Counted* object : objects)
		{
			pool.Destroy(object);
		}
	}

	// A type aligned beyond what an allocation gives by default: each object at its alignment, in every block
	TEST(ObjectPool, OverAlignedType)
	{
		ObjectPool<OverAligned> pool;
		Vector<OverAligned*>    objects;
		for (uint32_t index = 0; index < 100; ++index)
		{
			objects.PushBack(pool.Create());
			EXPECT_EQ(AddressOf(objects.Back()) % alignof(OverAligned), 0u) << index;
		}
		for (OverAligned* object : objects)
		{
			pool.Destroy(object);
		}
	}
}
