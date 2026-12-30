#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Output/OutputBucket.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/StringConversion.hpp"

#include <win32/dbghelp.h>

#include <string>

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

		// W: the debugger reads the A function's text in the ANSI code page
		std::wstring wideContent;
		StringConversion::StringToWString(std::string_view(content.CStr(), content.Length()), wideContent);
		OutputDebugStringW(wideContent.c_str());
	}

	/// @brief stdout and stderr (OutputDebugString is synchronous)
	void OutputService::PlatformFlush()
	{
		fflush(stdout);
		fflush(stderr);
	}
}
