#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Output/OutputBucket.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include <win32/dbghelp.h>

namespace hod::inline core
{
	/// @brief
	/// @param type
	/// @param content
	void OutputService::PlatformOutput(Output::Type type, const String& content)
	{
		if (type == Output::Type::Message)
		{
			fputs(content.CStr(), stdout);
		}
		else
		{
			fputs(content.CStr(), stderr);
		}

		OutputDebugStringA(content.CStr());
	}

	/// @brief stdout and stderr (OutputDebugString is synchronous)
	void OutputService::PlatformFlush()
	{
		fflush(stdout);
		fflush(stderr);
	}
}
