#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Editor/Build/ApplicationBuild.hpp>
#include <HodEngine/Editor/BuildSettings.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

namespace hod
{
	// The devices' alone for the players, the emulator's too while developing
	TEST(BuildSettings, DefaultAndroidAbis)
	{
		const BuildSettings  settings;
		const Vector<String> development = settings._abi._android.Get(Config::Development).GetAbis();
		ASSERT_EQ(development.Size(), 2u);
		EXPECT_EQ(development[0], "arm64-v8a");
		EXPECT_EQ(development[1], "x86_64");

		const Vector<String> shipping = settings._abi._android.Get(Config::Shipping).GetAbis();
		ASSERT_EQ(shipping.Size(), 1u);
		EXPECT_EQ(shipping[0], "arm64-v8a");
	}

	// Off unless asked for, never in Shipping
	TEST(BuildSettings, ValidationLayers)
	{
		BuildSettings settings;
		EXPECT_FALSE(settings.HasValidationLayers(Config::Development));
		EXPECT_FALSE(settings.HasValidationLayers(Config::Shipping));

		settings._validationLayers = true;
		EXPECT_TRUE(settings.HasValidationLayers(Config::Development));
		EXPECT_FALSE(settings.HasValidationLayers(Config::Shipping));
	}

	TEST(BuildSettings, CheckedByTheBuild)
	{
		BuildSettings settings;
		EXPECT_TRUE(ApplicationBuild::CheckBuildSettings(settings, Platform::Android, Config::Development).Empty());
		EXPECT_TRUE(ApplicationBuild::CheckBuildSettings(settings, Platform::Android, Config::Shipping).Empty());

		settings._abi._android._shipping._arm64 = false; // No ABI left
		EXPECT_EQ(ApplicationBuild::CheckBuildSettings(settings, Platform::Android, Config::Shipping).Size(), 1u);
		EXPECT_TRUE(ApplicationBuild::CheckBuildSettings(settings, Platform::Android, Config::Development).Empty()); // Each config on its own
		EXPECT_TRUE(ApplicationBuild::CheckBuildSettings(settings, Platform::Windows, Config::Shipping).Empty());
	}

	TEST(BuildSettings, SavedThenLoaded)
	{
		const bool ownsFileSystem = FileSystem::GetInstance() == nullptr;
		if (ownsFileSystem)
		{
			ASSERT_TRUE(FileSystem::CreateInstance()->Init());
		}
		const Path directory = FileSystem::GetTemporaryPath() / "HodBuildSettingsTests";
		FileSystem::GetInstance()->RemoveAll(directory);

		BuildSettings saved;
		saved._abi._android._development._x86_64 = false;
		saved._abi._android._shipping._x86_64 = true;
		saved._validationLayers = true;
		ASSERT_TRUE(ProjectSettingsManager::Save(directory, saved));

		// The validation layers are each user's
		String text;
		ASSERT_TRUE(FileSystem::GetInstance()->ReadAllText(ProjectSettingsManager::GetFilePath(directory, BuildSettings::GetReflectionDescriptor()), text));
		EXPECT_NE(text.Find("_abi"), String::Npos);
		EXPECT_EQ(text.Find("_validationLayers"), String::Npos);
		ASSERT_TRUE(FileSystem::GetInstance()->ReadAllText(ProjectSettingsManager::GetLocalFilePath(directory, BuildSettings::GetReflectionDescriptor()), text));
		EXPECT_EQ(text.Find("_abi"), String::Npos);
		EXPECT_NE(text.Find("_validationLayers"), String::Npos);

		ProjectSettingsManager* manager = ProjectSettingsManager::CreateInstance();
		EXPECT_EQ(BuildSettings::Get(), nullptr); // Not registered
		manager->Register<BuildSettings>();
		ASSERT_TRUE(manager->Load(directory));
		const BuildSettings* loaded = BuildSettings::Get();
		ASSERT_NE(loaded, nullptr);
		EXPECT_TRUE(loaded->_abi._android._development._arm64);
		EXPECT_FALSE(loaded->_abi._android._development._x86_64);
		EXPECT_TRUE(loaded->_validationLayers);
		EXPECT_TRUE(loaded->_abi._android._shipping._arm64);
		EXPECT_TRUE(loaded->_abi._android._shipping._x86_64);

		ProjectSettingsManager::DestroyInstance();
		FileSystem::GetInstance()->RemoveAll(directory);
		if (ownsFileSystem)
		{
			FileSystem::DestroyInstance();
		}
	}
}
