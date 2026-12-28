#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Assert.hpp"

#include "HodEngine/Core/Output/OutputService.hpp"

namespace hod::inline core
{
	bool _reportingAssert = false;

	void ReportAssert(const char* condition, const char* file, int line)
	{
		if (file != nullptr)
		{
			OutputService::AddOutput(file, line, Output::Type::Assert, "{} ({}:{})", condition, file, line);
		}
		else
		{
			OutputService::AddOutput(file, line, Output::Type::Assert, condition);
		}

		OutputService::Flush(); // What the outputs still hold written before the crash
	}
}
