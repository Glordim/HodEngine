#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/GameSystems/GameSystemsRegistrar.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>
#include <HodEngine/Core/Reflection/ReflectionDescriptor.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitLocal.hpp>

namespace hod
{
	class TestSettings : public ProjectSettings
	{
		REFLECTED_CLASS(TestSettings, ProjectSettings)

	public:
		int32_t _value = 1;
	};

	DESCRIBE_REFLECTED_CLASS(TestSettings)
	{
		HOD_PROPERTY(_value);
	}

	class TestLocalGroup
	{
		REFLECTED_CLASS_NO_VIRTUAL(TestLocalGroup)

	public:
		int32_t _shared = 1;
		int32_t _own = 1;
	};

	DESCRIBE_REFLECTED_CLASS(TestLocalGroup)
	{
		HOD_PROPERTY(_shared);
		HOD_PROPERTY(_own)->AddTrait<ReflectionTraitLocal>();
	}

	class TestLocalSettings : public ProjectSettings
	{
		REFLECTED_CLASS(TestLocalSettings, ProjectSettings)

	public:
		int32_t        _shared = 1;
		int32_t        _own = 1;
		TestLocalGroup _group;
	};

	DESCRIBE_REFLECTED_CLASS(TestLocalSettings)
	{
		HOD_PROPERTY(_shared);
		HOD_PROPERTY(_own)->AddTrait<ReflectionTraitLocal>();
		HOD_PROPERTY(_group);
	}

	class ProjectSettingsTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			_ownsFileSystem = FileSystem::GetInstance() == nullptr;
			if (_ownsFileSystem)
			{
				ASSERT_TRUE(FileSystem::CreateInstance()->Init());
			}
			_directory = FileSystem::GetTemporaryPath() / "HodProjectSettingsTests";
			FileSystem::GetInstance()->RemoveAll(_directory);

			ProjectSettingsManager::CreateInstance();
		}

		void TearDown() override
		{
			ProjectSettingsManager::DestroyInstance();
			FileSystem::GetInstance()->RemoveAll(_directory);
			if (_ownsFileSystem)
			{
				FileSystem::DestroyInstance();
			}
		}

		Path _directory;
		bool _ownsFileSystem = false;
	};

	TEST_F(ProjectSettingsTest, DefaultsWithoutFile)
	{
		ProjectSettingsManager* manager = ProjectSettingsManager::GetInstance();
		EXPECT_EQ(manager->Get<TestSettings>(), nullptr);

		TestSettings* settings = manager->Register<TestSettings>();
		ASSERT_NE(settings, nullptr);
		EXPECT_EQ(manager->Register<TestSettings>(), settings);
		EXPECT_EQ(manager->Get<TestSettings>(), settings);

		EXPECT_TRUE(manager->Load(_directory));
		EXPECT_EQ(settings->_value, 1);

		manager->Unregister<TestSettings>();
		EXPECT_EQ(manager->Get<TestSettings>(), nullptr);
		EXPECT_TRUE(manager->GetAll().Empty());
	}

	TEST_F(ProjectSettingsTest, SaveThenLoad)
	{
		ProjectSettingsManager* manager = ProjectSettingsManager::GetInstance();
		ASSERT_TRUE(manager->Load(_directory));

		TestSettings* settings = manager->Register<TestSettings>();
		settings->_value = 42;
		ASSERT_TRUE(manager->Save(*settings));
		EXPECT_TRUE(FileSystem::GetInstance()->Exists(ProjectSettingsManager::GetFilePath(_directory, TestSettings::GetReflectionDescriptor())));

		// Registered after the load (the project's runtime module reloaded)
		manager->Unregister<TestSettings>();
		settings = manager->Register<TestSettings>();
		EXPECT_EQ(settings->_value, 42);

		// Registered before the load (builtin settings at startup)
		ProjectSettingsManager::DestroyInstance();
		manager = ProjectSettingsManager::CreateInstance();
		settings = manager->Register<TestSettings>();
		EXPECT_EQ(settings->_value, 1);
		ASSERT_TRUE(manager->Load(_directory));
		EXPECT_EQ(settings->_value, 42);
	}

	TEST_F(ProjectSettingsTest, RegistrarUnregistersWithItsModule)
	{
		ProjectSettingsManager* manager = ProjectSettingsManager::GetInstance();
		{
			ModuleRegistration   registration;
			GameSystemsRegistrar gameSystemsRegistrar(registration);
			TestSettings*        settings = gameSystemsRegistrar.RegisterProjectSettings<TestSettings>();
			ASSERT_NE(settings, nullptr);
			EXPECT_EQ(manager->Get<TestSettings>(), settings);
		}
		EXPECT_EQ(manager->Get<TestSettings>(), nullptr);
	}

	TEST_F(ProjectSettingsTest, RegistrarDoesntTakeOverAnotherModulesSettings)
	{
		ProjectSettingsManager* manager = ProjectSettingsManager::GetInstance();
		ModuleRegistration      firstModule;
		TestSettings*           settings = GameSystemsRegistrar(firstModule).RegisterProjectSettings<TestSettings>();
		{
			ModuleRegistration secondModule;
			EXPECT_EQ(GameSystemsRegistrar(secondModule).RegisterProjectSettings<TestSettings>(), settings);
		}
		EXPECT_EQ(manager->Get<TestSettings>(), settings); // Still the first module's

		firstModule.UnregisterAll();
		EXPECT_EQ(manager->Get<TestSettings>(), nullptr);
	}

	TEST_F(ProjectSettingsTest, SavedWithoutLoadingItsFolder)
	{
		TestSettings saved;
		saved._value = 42;
		ASSERT_TRUE(ProjectSettingsManager::Save(_directory, saved)); // A new project's: its folder made, nothing loaded

		ProjectSettingsManager* manager = ProjectSettingsManager::GetInstance();
		TestSettings*           loaded = manager->Register<TestSettings>();
		ASSERT_TRUE(manager->Load(_directory));
		EXPECT_EQ(loaded->_value, 42);
	}

	TEST_F(ProjectSettingsTest, LocalOptionsInTheirOwnFile)
	{
		const Path projectFile = ProjectSettingsManager::GetFilePath(_directory, TestLocalSettings::GetReflectionDescriptor());
		const Path localFile = ProjectSettingsManager::GetLocalFilePath(_directory, TestLocalSettings::GetReflectionDescriptor());
		EXPECT_FALSE(ProjectSettingsManager::IsLocalFile(projectFile));
		EXPECT_TRUE(ProjectSettingsManager::IsLocalFile(localFile));

		TestLocalSettings saved;
		saved._shared = 2;
		saved._own = 3;
		saved._group._shared = 4;
		saved._group._own = 5;
		ASSERT_TRUE(ProjectSettingsManager::Save(_directory, saved));

		// Each option in one file only
		String projectText;
		String localText;
		ASSERT_TRUE(FileSystem::GetInstance()->ReadAllText(projectFile, projectText));
		ASSERT_TRUE(FileSystem::GetInstance()->ReadAllText(localFile, localText));
		EXPECT_NE(projectText.Find("_shared"), String::Npos);
		EXPECT_EQ(projectText.Find("_own"), String::Npos);
		EXPECT_NE(localText.Find("_own"), String::Npos);
		EXPECT_EQ(localText.Find("_shared"), String::Npos);

		ProjectSettingsManager* manager = ProjectSettingsManager::GetInstance();
		TestLocalSettings*      loaded = manager->Register<TestLocalSettings>();
		ASSERT_TRUE(manager->Load(_directory));
		EXPECT_EQ(loaded->_shared, 2);
		EXPECT_EQ(loaded->_own, 3);
		EXPECT_EQ(loaded->_group._shared, 4);
		EXPECT_EQ(loaded->_group._own, 5);
	}

	TEST_F(ProjectSettingsTest, FilesWrittenOnlyWhenTheyChange)
	{
		const Path projectFile = ProjectSettingsManager::GetFilePath(_directory, TestLocalSettings::GetReflectionDescriptor());
		const Path localFile = ProjectSettingsManager::GetLocalFilePath(_directory, TestLocalSettings::GetReflectionDescriptor());

		ProjectSettingsManager* manager = ProjectSettingsManager::GetInstance();
		ASSERT_TRUE(manager->Load(_directory));
		TestLocalSettings* settings = manager->Register<TestLocalSettings>();

		// The default values need no file
		EXPECT_FALSE(manager->IsProjectFileOutdated(*settings));
		ASSERT_TRUE(manager->Save(*settings));
		EXPECT_FALSE(FileSystem::GetInstance()->Exists(projectFile));
		EXPECT_FALSE(FileSystem::GetInstance()->Exists(localFile));

		settings->_group._own = 2; // A local option: nothing of the project's to write
		EXPECT_FALSE(manager->IsProjectFileOutdated(*settings));
		ASSERT_TRUE(manager->Save(*settings));
		EXPECT_FALSE(FileSystem::GetInstance()->Exists(projectFile));
		EXPECT_TRUE(FileSystem::GetInstance()->Exists(localFile));

		settings->_shared = 2;
		EXPECT_TRUE(manager->IsProjectFileOutdated(*settings));
		ASSERT_TRUE(manager->Save(*settings));
		EXPECT_TRUE(FileSystem::GetInstance()->Exists(projectFile));
		EXPECT_FALSE(manager->IsProjectFileOutdated(*settings));

		// Back to the default values: a file there says them
		settings->_shared = 1;
		settings->_group._own = 1;
		EXPECT_TRUE(manager->IsProjectFileOutdated(*settings));
		ASSERT_TRUE(manager->Save(*settings));
		settings->_shared = 9;
		settings->_group._own = 9;
		ASSERT_TRUE(manager->Load(_directory));
		EXPECT_EQ(settings->_shared, 1);
		EXPECT_EQ(settings->_group._own, 1);
	}

	TEST_F(ProjectSettingsTest, LocalOptionsReadOverTheProjects)
	{
		const Path projectFile = ProjectSettingsManager::GetFilePath(_directory, TestLocalSettings::GetReflectionDescriptor());
		const Path localFile = ProjectSettingsManager::GetLocalFilePath(_directory, TestLocalSettings::GetReflectionDescriptor());
		ASSERT_TRUE(FileSystem::GetInstance()->CreateDirectories(_directory));
		ASSERT_TRUE(FileSystem::GetInstance()->WriteAllText(projectFile, R"({"_shared": 2, "_own": 2, "_group": {"_shared": 2, "_own": 2}})"));
		ASSERT_TRUE(FileSystem::GetInstance()->WriteAllText(localFile, R"({"_shared": 3, "_own": 3, "_group": {"_shared": 3}, "_unknown": 3})"));

		ProjectSettingsManager* manager = ProjectSettingsManager::GetInstance();
		TestLocalSettings*      settings = manager->Register<TestLocalSettings>();
		EXPECT_TRUE(manager->Load(_directory));
		EXPECT_EQ(settings->_own, 3);
		EXPECT_EQ(settings->_group._own, 2); // Not in the local one
		EXPECT_EQ(settings->_shared, 2);     // Not a local option: ignored there
		EXPECT_EQ(settings->_group._shared, 2);

		// The project's can't be read: the local options are still
		ASSERT_TRUE(FileSystem::GetInstance()->WriteAllText(projectFile, "{"));
		settings->_own = 1;
		EXPECT_FALSE(manager->Load(_directory));
		EXPECT_EQ(settings->_own, 3);
	}
}
