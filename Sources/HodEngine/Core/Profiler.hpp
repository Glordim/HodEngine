#pragma once
#include "HodEngine/Core/Export.hpp"

namespace hod::inline core
{
	class HOD_CORE_API ProfilerScopedEvent
	{
	public:
		ProfilerScopedEvent(const char* name, const char* param = nullptr);
		~ProfilerScopedEvent();
	};

	HOD_CORE_API void ProfilerBeginEvent(const char* name, const char* param = nullptr);
	HOD_CORE_API void ProfilerEndEvent();
}

// The profiler's events, in the code only when a profiler is compiled (HOD_PROFILER_ENABLED, defined by Core for what links it: Superluminal,
// ENABLE_SUPERLUMINAL_PROFILER, never in Shipping). Without one they do nothing: their arguments compiled (checked) but never evaluated, a
// parameter formatted for them included, nothing of them left in the executable
#if defined(HOD_PROFILER_ENABLED)
	#define PROFILER_SCOPED_EVENT(Name) hod::ProfilerScopedEvent profilerScopedEvent(Name);
	#define PROFILER_SCOPED_EVENT_WITH_PARAM(Name, Param) hod::ProfilerScopedEvent profilerScopedEvent(Name, Param);
	#define PROFILER_BEGIN_EVENT(Name) hod::ProfilerBeginEvent(Name);
	#define PROFILER_BEGIN_EVENT_WITH_PARAM(Name, Param) hod::ProfilerBeginEvent(Name, Param);
	#define PROFILER_END_EVENT() hod::ProfilerEndEvent();
#else
	#define HOD_PROFILER_DISCARDED(Statement) \
		do                                    \
		{                                     \
			if constexpr (false)              \
			{                                 \
				Statement;                    \
			}                                 \
		} while (0);
	#define PROFILER_SCOPED_EVENT(Name) HOD_PROFILER_DISCARDED(hod::ProfilerScopedEvent profilerScopedEvent(Name))
	#define PROFILER_SCOPED_EVENT_WITH_PARAM(Name, Param) HOD_PROFILER_DISCARDED(hod::ProfilerScopedEvent profilerScopedEvent(Name, Param))
	#define PROFILER_BEGIN_EVENT(Name) HOD_PROFILER_DISCARDED(hod::ProfilerBeginEvent(Name))
	#define PROFILER_BEGIN_EVENT_WITH_PARAM(Name, Param) HOD_PROFILER_DISCARDED(hod::ProfilerBeginEvent(Name, Param))
	#define PROFILER_END_EVENT() HOD_PROFILER_DISCARDED(hod::ProfilerEndEvent())
#endif
