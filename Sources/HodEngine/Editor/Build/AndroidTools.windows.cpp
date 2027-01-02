#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Build/AndroidTools.hpp"

#include <HodEngine/Core/OS.hpp>

#include <Windows.h>

#include <string>

namespace hod::inline editor
{
	/// @brief The one its installer writes in the registry, then its default folder
	/// @return
	Vector<Path> AndroidTools::GetAndroidStudioJavaHomes()
	{
		Vector<Path> paths;

		constexpr const wchar_t* keyName = L"SOFTWARE\\Android Studio";
		DWORD                    size = 0; // In bytes, its end included
		if (RegGetValueW(HKEY_LOCAL_MACHINE, keyName, L"Path", RRF_RT_REG_SZ, nullptr, nullptr, &size) == ERROR_SUCCESS && size != 0)
		{
			std::wstring value(size / sizeof(wchar_t), L'\0');
			if (RegGetValueW(HKEY_LOCAL_MACHINE, keyName, L"Path", RRF_RT_REG_SZ, nullptr, value.data(), &size) == ERROR_SUCCESS)
			{
				paths.PushBack(Path::FromNative(value.c_str()) / "jbr");
			}
		}

		const String programFiles = OS::GetEnv("ProgramFiles");
		if (programFiles.Empty() == false)
		{
			paths.PushBack(Path(programFiles) / "Android" / "Android Studio" / "jbr");
		}
		return paths;
	}

	/// @brief
	/// @return
	Path AndroidTools::GetDefaultSdkPath()
	{
		const String localAppData = OS::GetEnv("LOCALAPPDATA");
		return localAppData.Empty() ? Path() : Path(localAppData) / "Android" / "Sdk";
	}
}
