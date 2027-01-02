#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <cstdint>
#include <string_view>

namespace hod::inline editor
{
	/// @brief What builds an APK on this machine, found without anything to set: the environment's first, otherwise what Android Studio installs. Gradle
	/// isn't one of them, its wrapper (in AndroidStudioTemplate) downloads it
	class HOD_EDITOR_API AndroidTools
	{
	public:
		static constexpr uint32_t MinimumJavaVersion = 17; // Gradle 9's and the Android Gradle plugin's

	public:
		/// @brief The Java running Gradle: JAVA_HOME's if it is recent enough (see MinimumJavaVersion), otherwise Android Studio's own
		/// @param javaHomePath Its folder (the one of its bin)
		/// @return false if there is none
		static bool FindJavaHome(Path& javaHomePath);
		/// @brief The Android SDK: ANDROID_HOME's, ANDROID_SDK_ROOT's (its previous name), otherwise where Android Studio installs it
		/// @return false if there is none
		static bool FindSdk(Path& sdkPath);

		/// @brief What is missing to build an APK
		/// @return Each one as the users read it, how to get it; empty if everything is there
		static Vector<String> FindMissing();

		static Path GetJavaPath(const Path& javaHomePath);

		/// @param release The content of the file named so in a Java's folder (JAVA_VERSION="21.0.3")
		/// @return Its major version (21; 8 or less, named 1.8: 1), 0 if it isn't said
		static uint32_t ParseJavaVersion(std::string_view release);

	private:
		static bool IsJavaHome(const Path& path);

		// Per platform (AndroidTools.<platform>.cpp), where Android Studio is installed by default, and its SDK
		static Vector<Path> GetAndroidStudioJavaHomes();
		static Path         GetDefaultSdkPath();
	};
}
