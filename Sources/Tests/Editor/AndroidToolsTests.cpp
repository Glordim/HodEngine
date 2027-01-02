#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/OS.hpp>
#include <HodEngine/Editor/Build/AndroidTools.hpp>
#include <HodEngine/Editor/Build/ApplicationBuild.hpp>

namespace hod
{
	namespace
	{
		/// @brief An environment variable changed for a test, its value of before given back at its end
		class ScopedEnv
		{
		public:
			ScopedEnv(const char* name, const Path& value)
			: _name(name)
			, _previous(OS::GetEnv(name))
			{
				OS::SetEnv(_name, value.GetString().CStr());
			}
			~ScopedEnv() { OS::SetEnv(_name, _previous.CStr()); }

		private:
			const char* _name;
			String      _previous;
		};

		class AndroidToolsTest : public ::testing::Test
		{
		protected:
			void SetUp() override
			{
				_directory = FileSystem::GetInstance()->GenerateTemporaryFilePath();
				FileSystem::GetInstance()->CreateDirectories(_directory);
			}
			void TearDown() override { FileSystem::GetInstance()->RemoveAll(_directory); }

			Path MakeJava(const char* name, const char* release)
			{
				const Path javaHome = _directory / name;
				FileSystem::GetInstance()->CreateDirectories(javaHome / "bin");
				FileSystem::GetInstance()->WriteAllText(AndroidTools::GetJavaPath(javaHome), "java");
				FileSystem::GetInstance()->WriteAllText(javaHome / "release", release);
				return javaHome;
			}

			Path _directory;
		};
	}

	TEST(AndroidTools, ParseJavaVersion)
	{
		EXPECT_EQ(AndroidTools::ParseJavaVersion("IMPLEMENTOR=\"JetBrains\"\r\nJAVA_VERSION=\"21.0.3\"\r\n"), 21u);
		EXPECT_EQ(AndroidTools::ParseJavaVersion("JAVA_VERSION=\"17\"\n"), 17u);
		EXPECT_EQ(AndroidTools::ParseJavaVersion("JAVA_VERSION=\"1.8.0_402\"\n"), 1u); // Java 8
		EXPECT_EQ(AndroidTools::ParseJavaVersion("OTHER_JAVA_VERSION=\"21\"\n"), 0u);
		EXPECT_EQ(AndroidTools::ParseJavaVersion("JAVA_VERSION=\"\"\n"), 0u);
		EXPECT_EQ(AndroidTools::ParseJavaVersion(""), 0u);
	}

	TEST_F(AndroidToolsTest, JavaOfTheEnvironment)
	{
		const Path      javaHome = MakeJava("Jav\xC3\xA9 21", "JAVA_VERSION=\"21.0.3\"\n"); // Any name
		const ScopedEnv environment("JAVA_HOME", javaHome);
		Path            found;
		ASSERT_TRUE(AndroidTools::FindJavaHome(found));
		EXPECT_EQ(found, javaHome);
	}

	// Another one (Android Studio's) or none, never the one Gradle would refuse
	TEST_F(AndroidToolsTest, JavaTooOldLeftOut)
	{
		const Path      javaHome = MakeJava("Java 8", "JAVA_VERSION=\"1.8.0_402\"\n");
		const ScopedEnv environment("JAVA_HOME", javaHome);
		Path            found;
		AndroidTools::FindJavaHome(found);
		EXPECT_NE(found, javaHome);
	}

	TEST_F(AndroidToolsTest, SdkOfTheEnvironment)
	{
		const Path sdk = _directory / "Sdk";
		FileSystem::GetInstance()->CreateDirectories(sdk / "platforms");
		Path found;
		{
			const ScopedEnv home("ANDROID_HOME", sdk);
			ASSERT_TRUE(AndroidTools::FindSdk(found));
			EXPECT_EQ(found, sdk);
		}
		{
			const ScopedEnv home("ANDROID_HOME", _directory / "Nowhere"); // Not there: the next one
			const ScopedEnv root("ANDROID_SDK_ROOT", sdk);
			ASSERT_TRUE(AndroidTools::FindSdk(found));
			EXPECT_EQ(found, sdk);
		}
	}

	// The phones' alone for the players, the emulator's too while developing
	TEST(AndroidTools, AbisOfAConfig)
	{
		const Vector<String> development = ApplicationBuild::GetAndroidAbis(Config::Development);
		ASSERT_EQ(development.Size(), 2u);
		EXPECT_EQ(development[0], "arm64-v8a");
		EXPECT_EQ(development[1], "x86_64");

		const Vector<String> shipping = ApplicationBuild::GetAndroidAbis(Config::Shipping);
		ASSERT_EQ(shipping.Size(), 1u);
		EXPECT_EQ(shipping[0], "arm64-v8a");
	}
}
