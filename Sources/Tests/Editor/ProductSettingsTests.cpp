#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Editor/ProductSettings.hpp>
#include <HodEngine/GameSystems/ProductIdentity.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

#include <filesystem>

namespace hod
{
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
		std::filesystem::remove_all(directory.GetString().CStr());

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
		std::filesystem::remove_all(directory.GetString().CStr());
		if (ownsFileSystem)
		{
			FileSystem::DestroyInstance();
		}
	}
}
