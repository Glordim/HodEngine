#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Output/OutputBucket.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include <android/log.h>

namespace hod::inline core
{
	/// @brief
	/// @param type
	/// @param content
	void OutputService::PlatformOutput(Output::Type type, const String& content)
	{
		if (type == Output::Type::Message)
		{
			__android_log_print(ANDROID_LOG_INFO, "HodEngine", "%s", content.CStr());
		}
		else
		{
			__android_log_print(ANDROID_LOG_ERROR, "HodEngine", "%s", content.CStr());
		}
	}

	/// @brief __android_log_print is synchronous, nothing to write
	void OutputService::PlatformFlush() {}
}
