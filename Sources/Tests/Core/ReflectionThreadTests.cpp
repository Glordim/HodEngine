#include <gtest/gtest.h>

#include <HodEngine/Core/Reflection/ReflectionDescriptor.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>

#include <array>
#include <atomic>
#include <barrier>
#include <cstdint>
#include <thread>
#include <utility>
#include <vector>

namespace hod
{
	template<uint32_t>
	class DescribedOnce
	{
		REFLECTED_CLASS_NO_PARENT(DescribedOnce)

	public:
		virtual ~DescribedOnce() = default;

		int32_t _first = 0;
		int32_t _second = 0;
	};

	template<uint32_t _Index_>
	void DescribedOnce<_Index_>::FillReflectionDescriptorUser(ReflectionDescriptor& reflectionDescriptor)
	{
		HOD_PROPERTY(_first);
		std::this_thread::yield();
		HOD_PROPERTY(_second);
	}

	template<uint32_t... _Indices_>
	std::array<ReflectionDescriptor& (*)(), sizeof...(_Indices_)> GetDescriptorFunctions(std::integer_sequence<uint32_t, _Indices_...>)
	{
		return {&DescribedOnce<_Indices_>::GetReflectionDescriptor...};
	}

	// Asked for by several threads at once (the loading ones reading what the game uses): described by the first one, whole for the others
	TEST(Reflection, DescribedOnceForSeveralThreads)
	{
		constexpr uint32_t       threadCount = 8;
		const auto               functions = GetDescriptorFunctions(std::make_integer_sequence<uint32_t, 200>());
		std::barrier             barrier(threadCount);
		std::atomic<uint32_t>    wrongCount = 0;
		std::vector<std::thread> threads;
		for (uint32_t index = 0; index < threadCount; ++index)
		{
			threads.emplace_back(
				[&]()
				{
					for (ReflectionDescriptor& (*function)() : functions)
					{
						barrier.arrive_and_wait();
						ReflectionDescriptor& descriptor = function();
						if (descriptor.GetProperties().Size() != 2 || descriptor.GetDisplayName().Empty() || descriptor.GetProperties()[1]->GetDisplayName() != "Second")
						{
							++wrongCount;
						}
					}
				});
		}
		for (std::thread& thread : threads)
		{
			thread.join();
		}
		EXPECT_EQ(wrongCount, 0u);
	}
}
