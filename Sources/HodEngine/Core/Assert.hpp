#pragma once
#include "HodEngine/Core/Export.hpp"

#include "HodEngine/Core/Debug.hpp"
#include "HodEngine/Core/SourceLocation.hpp"

namespace hod::inline core
{
	// Macro ensures the crash triggers in caller code
#define Crash()                \
	int* invalidPtr = nullptr; \
	*invalidPtr = 0;

	// Avoid nested assert (from Output)
	HOD_CORE_API extern bool _reportingAssert;

	/// Writes "[Assert] condition (file:line)": its location written, unlike a message's, its condition not saying where it is; the condition
	/// alone without a file (Shipping: the crash's callstack identifies it)
	HOD_CORE_API void ReportAssert(const char* condition, const char* file, int line);

	// Macro ensures the assert triggers in caller code. Fatal in every config, Shipping too: its condition reported, without its file and line there
	// (HOD_SOURCE_LOCATION). Its names qualified: usable out of the namespace hod (a project's code); one statement (an else after it stays its caller's)
#define Assert(condition)                                         \
	do                                                            \
	{                                                             \
		if (!(condition) && ::hod::_reportingAssert == false)     \
		{                                                         \
			::hod::_reportingAssert = true;                       \
			::hod::ReportAssert(#condition, HOD_SOURCE_LOCATION); \
			if (::hod::Debug::IsDebuggerAttached())               \
				Break();                                          \
			Crash();                                              \
		}                                                         \
	} while (0)
}
