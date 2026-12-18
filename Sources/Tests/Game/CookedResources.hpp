#pragma once
#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/GameSystems/Resource/ResourceContainer.hpp>
#include <HodEngine/GameSystems/Resource/ResourceHandle.hpp>
#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>
#include <HodEngine/GameSystems/Resource/ResourceVariant.hpp>

#include <filesystem>

namespace hod
{
	/// @brief Resources cooked in a directory of their own, loaded by a ResourceManager as an application's: a member of a test's fixture, before
	/// what references them (destroyed after it)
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
			_directory = FileSystem::GetTemporaryPath() / "HodCookedResources";
			std::filesystem::remove_all(_directory.GetString().CStr());
			EXPECT_TRUE(FileSystem::GetInstance()->CreateDirectories(_directory / ResourceVariant::UnlocalizedName));
			ResourceManager::CreateInstance()->SetResourceDirectory(_directory);
		}

		~CookedResources()
		{
			ResourceManager::DestroyInstance();
			std::filesystem::remove_all(_directory.GetString().CStr());
			if (_ownsFileSystem)
			{
				FileSystem::DestroyInstance();
			}
		}

		CookedResources(const CookedResources&) = delete;
		CookedResources& operator=(const CookedResources&) = delete;

		/// @return Null if it can't be loaded
		template<typename _Resource_>
		ResourceHandle<_Resource_> Load(ResourceContainer& container)
		{
			const UID uid = UID::GenerateUID();
			EXPECT_TRUE(container.Save(_directory / ResourceVariant::UnlocalizedName / (uid.ToString() + ".res"), _directory));
			return ResourceManager::GetInstance()->GetResource<_Resource_>(uid);
		}

	private:
		Path _directory;
		bool _ownsFileSystem = false;
	};
}
