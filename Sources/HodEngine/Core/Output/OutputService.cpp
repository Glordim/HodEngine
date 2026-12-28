#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Output/OutputBucket.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

namespace hod::inline core
{
	static thread_local Vector<OutputBucket*> _buckets;

	/// @brief Written "[Type] content", without its location (a console's work to show it)
	/// @param fileName Where it is written in the sources (HOD_SOURCE_LOCATION, nullptr in Shipping), not written in the text
	/// @param lineNumber
	/// @param type
	/// @param format
	void OutputService::AddOutput([[maybe_unused]] const char* fileName, [[maybe_unused]] int lineNumber, Output::Type type, const char* format)
	{
		for (OutputBucket* bucket : _buckets)
		{
			bucket->AddOutput(Output(type, format));
		}

		String content = fmt::format("[{}] {}\n", Output::GetTypeName(type), format).c_str();
		PlatformOutput(type, content);
	}

	/// @brief The buckets are in memory, nothing to write
	void OutputService::Flush()
	{
		PlatformFlush();
	}

	/// @brief
	/// @param bucket
	void OutputService::PushBucket(OutputBucket& bucket)
	{
		_buckets.push_back(&bucket);
	}

	/// @brief
	void OutputService::PopBucket()
	{
		_buckets.PopBack();
	}
}
