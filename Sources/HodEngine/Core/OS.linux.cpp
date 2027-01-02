#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/OS.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include <cstdlib>

namespace hod::inline core
{
	bool OS::OpenFileWithDefaultApp(const char* filePath)
	{
		return std::system(fmt::format("xdg-open {}", filePath).c_str()) == 0;
	}

	bool OS::SetEnv(const char* name, const char* value)
	{
		if (setenv(name, value, 1) != 0)
		{
			OUTPUT_ERROR("OS::SetEnv: set {}={} fail ({})", name, value, OS::GetErrnoMessage());
			return false;
		}
		return true;
	}

	/// @brief
	/// @param name
	/// @return
	String OS::GetEnv(const char* name)
	{
		const char* value = std::getenv(name);
		return value != nullptr ? String(value) : String();
	}

	/// @brief
	/// @param argc
	/// @param argv
	/// @return
	Vector<String> OS::GetLaunchArguments(int argc, char** argv)
	{
		Vector<String> arguments; // UTF-8 already
		for (int index = 0; index < argc; ++index)
		{
			arguments.PushBack(argv[index]);
		}
		return arguments;
	}
}
