#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Build/AndroidTools.hpp"

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/OS.hpp>
#include <HodEngine/Core/StringConversion.hpp>

#include <fmt/format.h>

namespace hod::inline editor
{
	/// @brief
	/// @param javaHomePath
	/// @return
	bool AndroidTools::FindJavaHome(Path& javaHomePath)
	{
		const Path environmentPath(OS::GetEnv("JAVA_HOME"));
		if (IsJavaHome(environmentPath))
		{
			javaHomePath = environmentPath;
			return true;
		}
		for (const Path& path : GetAndroidStudioJavaHomes())
		{
			if (IsJavaHome(path))
			{
				javaHomePath = path;
				return true;
			}
		}
		return false;
	}

	/// @brief
	/// @param sdkPath
	/// @return
	bool AndroidTools::FindSdk(Path& sdkPath)
	{
		for (const Path& path : {Path(OS::GetEnv("ANDROID_HOME")), Path(OS::GetEnv("ANDROID_SDK_ROOT")), GetDefaultSdkPath()})
		{
			if (path.Empty() == false && FileSystem::GetInstance()->IsDirectory(path / "platforms"))
			{
				sdkPath = path;
				return true;
			}
		}
		return false;
	}

	/// @brief
	/// @return
	Vector<String> AndroidTools::FindMissing()
	{
		Vector<String> missing;
		Path           path;
		if (FindJavaHome(path) == false)
		{
			missing.PushBack(fmt::format("no Java {} or more to run Gradle: install Android Studio, which has its own, or set JAVA_HOME", MinimumJavaVersion).c_str());
		}
		if (FindSdk(path) == false)
		{
			missing.PushBack("no Android SDK: install it from Android Studio (its SDK Manager), or set ANDROID_HOME");
		}
		return missing;
	}

	/// @brief
	/// @param javaHomePath
	/// @return
	Path AndroidTools::GetJavaPath(const Path& javaHomePath)
	{
#if defined(PLATFORM_WINDOWS)
		return javaHomePath / "bin" / "java.exe";
#else
		return javaHomePath / "bin" / "java";
#endif
	}

	/// @brief
	/// @param release
	/// @return
	uint32_t AndroidTools::ParseJavaVersion(std::string_view release)
	{
		constexpr std::string_view key = "JAVA_VERSION=\"";
		size_t                     begin = release.find(key);
		while (begin != std::string_view::npos && begin != 0 && release[begin - 1] != '\n') // Not the end of another key
		{
			begin = release.find(key, begin + 1);
		}
		if (begin == std::string_view::npos)
		{
			return 0;
		}
		begin += key.size();

		size_t end = begin;
		while (end < release.size() && release[end] >= '0' && release[end] <= '9')
		{
			++end;
		}
		uint32_t version = 0;
		return StringConversion::ParseInt(StringView(release.data() + begin, static_cast<uint32_t>(end - begin)), version) ? version : 0;
	}

	/// @brief
	/// @param path
	/// @return
	bool AndroidTools::IsJavaHome(const Path& path)
	{
		String release;
		return path.Empty() == false && FileSystem::GetInstance()->Exists(GetJavaPath(path)) && FileSystem::GetInstance()->ReadAllText(path / "release", release) &&
		       ParseJavaVersion(std::string_view(release.CStr(), release.Length())) >= MinimumJavaVersion;
	}
}
