#pragma once
#include "HodEngine/Core/Export.hpp"

#include "HodEngine/Core/String.hpp"
#include "HodEngine/Core/Vector.hpp"

namespace hod::inline core
{
	class HOD_CORE_API OS
	{
	public:
		static bool ReadClipboard(String& value);
		static bool WriteClipboard(const std::string_view& value);

		static bool OpenFileWithDefaultApp(const char* filePath);
		static bool SetEnv(const char* name, const char* value);
		/// @brief An environment variable, in UTF-8
		/// @return Its value, empty without it
		static String GetEnv(const char* name);

		/// @brief The arguments the program was launched with, in UTF-8 as every text of the engine: argv elsewhere, read again on Windows from its
		/// command line (GetCommandLineW), its argv being in the ANSI code page
		/// @param argc, argv main's
		static Vector<String> GetLaunchArguments(int argc, char** argv);

#if defined(PLATFORM_WINDOWS)
		static String GetLastWin32ErrorMessage();
#endif
		static const char* GetErrnoMessage();
	};
}
