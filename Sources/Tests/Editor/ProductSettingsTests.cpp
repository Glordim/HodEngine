#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Editor/Build/ApplicationBuild.hpp>
#include <HodEngine/Editor/EditorReflectedObject.hpp>
#include <HodEngine/Editor/EditorReflectedProperty.hpp>
#include <HodEngine/Editor/ProductSettings.hpp>
#include <HodEngine/Editor/ReflectionDrawer.hpp>
#include <HodEngine/GameSystems/ProductIdentity.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

namespace hod
{
	TEST(ProductSettings, ExecutableNameFromItsName)
	{
		ProductSettings settings;
		settings._name = "Circle: The Game?";
		EXPECT_EQ(settings.GetExecutableName(), "Circle The Game"); // Spaces kept, what a file name can't have removed

		settings._executableName = "circle/run";
		EXPECT_EQ(settings.GetExecutableName(), "circlerun"); // The override, made a file name too
	}

	// Its field shows what empty gives, its name made a file name
	TEST(ProductSettings, ExecutableNamePlaceholder)
	{
		ProductSettings settings;
		settings._name = "Circle: The Game?";

		EditorReflectedObject    object(Vector<void*>({&settings}), &ProductSettings::GetReflectionDescriptor(), nullptr, nullptr);
		EditorReflectedProperty* executableName = object.FindProperty("_executableName");
		ASSERT_NE(executableName, nullptr);
		EXPECT_EQ(ReflectionDrawer::GetPlaceholder(*executableName), "Circle The Game");

		settings._name = "???";
		EXPECT_TRUE(ReflectionDrawer::GetPlaceholder(*executableName).Empty()); // Nothing left: nothing shown, the build says why
	}

	TEST(ProductSettings, MakeFileName)
	{
		// No space nor dot at its ends, no control character, UTF-8 kept
		EXPECT_EQ(ProductSettings::MakeFileName("  ..Game.. "), "Game");
		EXPECT_EQ(ProductSettings::MakeFileName("Game\tOne"), "GameOne");
		EXPECT_EQ(ProductSettings::MakeFileName("Jeu d'\xC3\xA9t\xC3\xA9"), "Jeu d'\xC3\xA9t\xC3\xA9");
		EXPECT_EQ(ProductSettings::MakeFileName("???"), ""); // Nothing left

		// A device of Windows, whatever follows its first dot
		EXPECT_EQ(ProductSettings::MakeFileName("Con"), "Con_");
		EXPECT_EQ(ProductSettings::MakeFileName("nul.v2"), "nul_.v2");
		EXPECT_EQ(ProductSettings::MakeFileName("Console"), "Console");
		EXPECT_EQ(ProductSettings::MakeFileName("COM10"), "COM10");
	}

	TEST(ProductSettings, CheckedByTheBuild)
	{
		ProductSettings settings;
		settings._identifier = "com.studio.circle";
		EXPECT_EQ(ApplicationBuild::CheckProductSettings(settings, Platform::Windows).Size(), 1u); // No name, its executable's not refused again
		EXPECT_EQ(ApplicationBuild::CheckProductSettings(settings, Platform::Android).Size(), 1u);

		settings._name = "???";
		EXPECT_EQ(ApplicationBuild::CheckProductSettings(settings, Platform::Windows).Size(), 1u); // Nothing left of it for its executable
		EXPECT_TRUE(ApplicationBuild::CheckProductSettings(settings, Platform::Android).Empty());  // No executable there

		settings._executableName = "circle";
		EXPECT_TRUE(ApplicationBuild::CheckProductSettings(settings, Platform::Windows).Empty());

		settings._name = "";
		EXPECT_EQ(ApplicationBuild::CheckProductSettings(settings, Platform::Windows).Size(), 1u); // A name still needed: its window's title

		settings._name = "Circle";
		settings._executableName = "?";
		EXPECT_EQ(ApplicationBuild::CheckProductSettings(settings, Platform::Linux).Size(), 1u); // The override made a file name too

		settings._executableName = "";
		settings._version._minor = 65535;
		EXPECT_TRUE(ApplicationBuild::CheckProductSettings(settings, Platform::Windows).Empty());
		settings._version._minor = 65536;
		EXPECT_EQ(ApplicationBuild::CheckProductSettings(settings, Platform::Windows).Size(), 1u); // 16 bits in its version resource
		EXPECT_TRUE(ApplicationBuild::CheckProductSettings(settings, Platform::Linux).Empty());
	}

	// Its applicationId, its namespace and its versionCode
	TEST(ProductSettings, CheckedByTheAndroidBuild)
	{
		ProductSettings settings;
		settings._name = "Circle";

		auto isRefused = [&settings](const char* identifier)
		{
			settings._identifier = identifier;
			EXPECT_TRUE(ApplicationBuild::CheckProductSettings(settings, Platform::Windows).Empty()); // Android's rules only
			return ApplicationBuild::CheckProductSettings(settings, Platform::Android).Size() == 1;
		};
		for (const char* identifier : {"com.studio.circle", "com.studio2.my_Game", "a.b"})
		{
			EXPECT_FALSE(isRefused(identifier)) << identifier;
		}
		for (const char* identifier :
		     {"", "circle", "com.", ".com.circle", "com..circle", "com.2studio", "com._studio", "com.my-studio", "com.my studio", "com.\xC3\xA9t\xC3\xA9", "com.studio.new"})
		{
			EXPECT_TRUE(isRefused(identifier)) << identifier;
		}

		settings._identifier = "com.studio.circle";
		settings._version._major = 0;
		settings._version._minor = 0;
		settings._version._patch = 0;
		EXPECT_EQ(ApplicationBuild::CheckProductSettings(settings, Platform::Android).Size(), 1u);
	}

	TEST(ProductSettings, AndroidVersionCode)
	{
		auto getVersionCode = [](uint32_t major, uint32_t minor, uint32_t patch)
		{
			ProductVersion version;
			version._major = major;
			version._minor = minor;
			version._patch = patch;
			return version.GetAndroidVersionCode();
		};
		EXPECT_EQ(getVersionCode(1, 2, 3), 1002003u);
		EXPECT_EQ(getVersionCode(0, 0, 1), 1u);
		EXPECT_EQ(getVersionCode(2099, 999, 999), 2099999999u); // Google Play's limit is 2100000000
		EXPECT_EQ(getVersionCode(0, 0, 0), 0u);
		EXPECT_EQ(getVersionCode(2100, 0, 0), 0u);
		EXPECT_EQ(getVersionCode(0, 1000, 0), 0u);
		EXPECT_EQ(getVersionCode(0, 0, 1000), 0u);
	}

	TEST(ProductSettings, AndroidString)
	{
		EXPECT_EQ(ApplicationBuild::MakeAndroidString("Circle"), "\"Circle\"");
		EXPECT_EQ(ApplicationBuild::MakeAndroidString("@it's  \"<R&D>\" \\n"), "\"@it\\'s  \\\"&lt;R&amp;D&gt;\\\" \\\\n\"");
		EXPECT_EQ(ApplicationBuild::MakeAndroidString("\xC3\xA9t\xC3\xA9\x01"), "\"\xC3\xA9t\xC3\xA9\""); // UTF-8 kept, no control character
	}

	TEST(ProductSettings, FillIdentity)
	{
		const bool ownsIdentity = ProductIdentity::GetInstance() == nullptr;
		if (ownsIdentity)
		{
			ProductIdentity::CreateInstance();
		}

		ProductSettings settings;
		settings._name = "Circle";
		settings._identifier = "com.studio.circle";
		settings._company = "Studio";
		settings._version._major = 1;
		settings._version._minor = 2;
		settings._version._patch = 3;
		settings.FillIdentity(*ProductIdentity::GetInstance());

		const ProductIdentity& identity = *ProductIdentity::GetInstance();
		EXPECT_EQ(identity._name, "Circle");
		EXPECT_EQ(identity._identifier, "com.studio.circle");
		EXPECT_EQ(identity._company, "Studio");
		EXPECT_EQ(identity._majorVersion, 1u);
		EXPECT_EQ(identity._minorVersion, 2u);
		EXPECT_EQ(identity._patchVersion, 3u);

		if (ownsIdentity)
		{
			ProductIdentity::DestroyInstance();
		}
	}

	TEST(ProductSettings, SavedThenLoaded)
	{
		const bool ownsFileSystem = FileSystem::GetInstance() == nullptr;
		if (ownsFileSystem)
		{
			ASSERT_TRUE(FileSystem::CreateInstance()->Init());
		}
		const Path directory = FileSystem::GetTemporaryPath() / "HodProductSettingsTests";
		FileSystem::GetInstance()->RemoveAll(directory);

		ProductSettings saved;
		saved._name = "Circle";
		saved._identifier = "com.studio.circle";
		saved._version._major = 1;
		saved._version._minor = 2;
		saved._version._patch = 3;
		ASSERT_TRUE(ProjectSettingsManager::Save(directory, saved)); // Without loading the folder: a new project's

		ProjectSettingsManager* manager = ProjectSettingsManager::CreateInstance();
		EXPECT_EQ(ProductSettings::Get(), nullptr); // Not registered
		ProductSettings* loaded = manager->Register<ProductSettings>();
		ASSERT_TRUE(manager->Load(directory));
		ASSERT_EQ(ProductSettings::Get(), loaded);
		EXPECT_EQ(loaded->_name, "Circle");
		EXPECT_EQ(loaded->_identifier, "com.studio.circle");
		EXPECT_EQ(loaded->_version._major, 1u);
		EXPECT_EQ(loaded->_version._minor, 2u);
		EXPECT_EQ(loaded->_version._patch, 3u);

		ProjectSettingsManager::DestroyInstance();
		FileSystem::GetInstance()->RemoveAll(directory);
		if (ownsFileSystem)
		{
			FileSystem::DestroyInstance();
		}
	}

	TEST(ProductSettings, ApkFileName)
	{
		ProductSettings settings;
		settings._name = "Circle: The Game?";
		settings._identifier = "com.studio.game";
		settings._version._major = 1;
		settings._version._minor = 2;
		settings._version._patch = 3;
		EXPECT_EQ(ApplicationBuild::GetApkFileName(settings, Config::Development), "Circle The Game-1.2.3.apk");
		EXPECT_EQ(ApplicationBuild::GetApkFileName(settings, Config::Shipping), "Circle The Game-1.2.3-unsigned.apk");

		settings._name = "???"; // Nothing left of it in a file name
		EXPECT_EQ(ApplicationBuild::GetApkFileName(settings, Config::Development), "com.studio.game-1.2.3.apk");
	}
}
