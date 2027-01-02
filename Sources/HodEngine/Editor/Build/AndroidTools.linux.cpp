#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Build/AndroidTools.hpp"

#include <HodEngine/Core/OS.hpp>

namespace hod::inline editor
{
	/// @brief
	/// @return
	Vector<Path> AndroidTools::GetAndroidStudioJavaHomes()
	{
		Vector<Path> paths;
		paths.PushBack(Path("/opt/android-studio/jbr"));
		paths.PushBack(Path("/usr/local/android-studio/jbr"));
		if (const String home = OS::GetEnv("HOME"); home.Empty() == false)
		{
			paths.PushBack(Path(home) / "android-studio" / "jbr");
		}
		return paths;
	}

	/// @brief
	/// @return
	Path AndroidTools::GetDefaultSdkPath()
	{
		const String home = OS::GetEnv("HOME");
		return home.Empty() ? Path() : Path(home) / "Android" / "Sdk";
	}
}
