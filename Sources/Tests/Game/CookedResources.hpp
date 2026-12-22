#pragma once
#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>
#include <HodEngine/GameSystems/Resource/ResourceContainer.hpp>
#include <HodEngine/GameSystems/Resource/ResourceHandle.hpp>
#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>
#include <HodEngine/GameSystems/Resource/ResourceVariant.hpp>

#include <filesystem>

namespace hod
{
	/// @brief Resources cooked in a directory of their own, loaded by a ResourceManager as an application's (on the threads of a BackgroundScheduler): a
	/// member of a test's fixture, before what references them (destroyed after it)
	class CookedResources
	{
	public:
		CookedResources()
		{
			_ownsFileSystem = FileSystem::GetInstance() == nullptr;
			if (_ownsFileSystem)
			{
				EXPECT_TRUE(FileSystem::CreateInstance()->Init());
			}
			_directory = FileSystem::GetTemporaryPath() / ("HodCookedResources_" + UID::GenerateUID().ToString()); // Tests run at the same time have theirs
			EXPECT_TRUE(FileSystem::GetInstance()->CreateDirectories(_directory / ResourceVariant::UnlocalizedName));
			_ownsBackgroundScheduler = BackgroundScheduler::GetInstance() == nullptr;
			if (_ownsBackgroundScheduler)
			{
				BackgroundScheduler::CreateInstance();
			}
			ResourceManager::CreateInstance()->SetResourceDirectory(_directory);
		}

		~CookedResources()
		{
			ResourceManager::DestroyInstance();
			if (_ownsBackgroundScheduler)
			{
				BackgroundScheduler::DestroyInstance();
			}
			std::filesystem::remove_all(_directory.GetString().CStr());
			if (_ownsFileSystem)
			{
				FileSystem::DestroyInstance();
			}
		}

		CookedResources(const CookedResources&) = delete;
		CookedResources& operator=(const CookedResources&) = delete;

		/// @brief Cooked only, not loaded
		void Save(ResourceContainer& container, const UID& uid)
		{
			EXPECT_TRUE(container.Save(GetPath(uid), _directory));
		}

		UID Save(ResourceContainer& container)
		{
			const UID uid = UID::GenerateUID();
			Save(container, uid);
			return uid;
		}

		/// @return Null if it can't be loaded
		template<typename _Resource_>
		ResourceHandle<_Resource_> Load(ResourceContainer& container)
		{
			return ResourceManager::GetInstance()->GetResource<_Resource_>(Save(container));
		}

		/// @brief Can't be loaded anymore; loaded, it stays
		void DeleteFile(const UID& uid)
		{
			EXPECT_TRUE(std::filesystem::remove(GetPath(uid).GetString().CStr()));
		}

	private:
		Path GetPath(const UID& uid) const
		{
			return _directory / ResourceVariant::UnlocalizedName / (uid.ToString() + ".res");
		}

		Path _directory;
		bool _ownsFileSystem = false;
		bool _ownsBackgroundScheduler = false;
	};
}
