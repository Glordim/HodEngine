#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/BuildSettings.hpp"

#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

#include <HodEngine/Core/Reflection/Traits/ReflectionTraitColumns.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitDisplayName.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitTabs.hpp>

namespace hod::inline editor
{
	DESCRIBE_REFLECTED_CLASS(AndroidConfigBuildSettings)
	{
		ReflectionProperty* arm64Property = HOD_PROPERTY(_arm64);
		arm64Property->AddTrait<ReflectionTraitDisplayName>("arm64");
		arm64Property->AddTrait<ReflectionTraitDescription>("The phones and the tablets. Each processor is compiled and adds its code to the APK; a build is refused "
		                                                    "without any");
		ReflectionProperty* x86_64Property = HOD_PROPERTY(_x86_64);
		x86_64Property->AddTrait<ReflectionTraitDisplayName>("x86_64");
		x86_64Property->AddTrait<ReflectionTraitDescription>("The emulator of a PC, some Chromebooks");
	}

	DESCRIBE_REFLECTED_CLASS(AndroidBuildSettings)
	{
		HOD_PROPERTY(_development);
		HOD_PROPERTY(_shipping);
	}

	DESCRIBE_REFLECTED_CLASS(BuildSettings)
	{
		HOD_TRAIT(ReflectionTraitTabs); // One by platform

		HOD_PROPERTY(_android)->AddTrait<ReflectionTraitColumns>(); // Its configs side by side
	}

	/// @brief
	/// @return
	Vector<String> AndroidConfigBuildSettings::GetAbis() const
	{
		Vector<String> abis;
		if (_arm64)
		{
			abis.PushBack("arm64-v8a");
		}
		if (_x86_64)
		{
			abis.PushBack("x86_64");
		}
		return abis;
	}

	/// @brief
	AndroidBuildSettings::AndroidBuildSettings()
	{
		_development._x86_64 = true;
	}

	/// @brief
	/// @param config
	/// @return
	const AndroidConfigBuildSettings& AndroidBuildSettings::Get(Config config) const
	{
		return config == Config::Shipping ? _shipping : _development;
	}

	/// @brief
	/// @return
	const BuildSettings* BuildSettings::Get()
	{
		ProjectSettingsManager* projectSettingsManager = ProjectSettingsManager::GetInstance();
		return projectSettingsManager != nullptr ? projectSettingsManager->Get<BuildSettings>() : nullptr;
	}
}
