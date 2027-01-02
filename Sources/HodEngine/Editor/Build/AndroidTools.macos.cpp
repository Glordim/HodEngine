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
		paths.PushBack(Path("/Applications/Android Studio.app/Contents/jbr/Contents/Home"));
		return paths;
	}

	/// @brief
	/// @return
	Path AndroidTools::GetDefaultSdkPath()
	{
		const String home = OS::GetEnv("HOME");
		return home.Empty() ? Path() : Path(home) / "Library" / "Android" / "sdk";
	}
}
