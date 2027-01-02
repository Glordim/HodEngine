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
		settings._buildNumber = 7;
		settings.FillIdentity(*ProductIdentity::GetInstance());

		const ProductIdentity& identity = *ProductIdentity::GetInstance();
		EXPECT_EQ(identity._name, "Circle");
		EXPECT_EQ(identity._identifier, "com.studio.circle");
		EXPECT_EQ(identity._company, "Studio");
		EXPECT_EQ(identity._majorVersion, 1u);
		EXPECT_EQ(identity._minorVersion, 2u);
		EXPECT_EQ(identity._patchVersion, 3u);
		EXPECT_EQ(identity._buildNumber, 7u);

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
		saved._buildNumber = 7;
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
		EXPECT_EQ(loaded->_buildNumber, 7u);

		ProjectSettingsManager::DestroyInstance();
		FileSystem::GetInstance()->RemoveAll(directory);
		if (ownsFileSystem)
		{
			FileSystem::DestroyInstance();
		}
	}
}
