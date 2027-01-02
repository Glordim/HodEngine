#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/BuildSettings.hpp"

#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

#include <HodEngine/Core/Reflection/Traits/ReflectionTraitColumns.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitDevelopmentOnly.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitDisplayName.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitLocal.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitTabs.hpp>

namespace hod::inline editor
{
	DESCRIBE_REFLECTED_CLASS(AndroidConfigAbiSettings)
	{
		ReflectionProperty* arm64Property = HOD_PROPERTY(_arm64);
		arm64Property->AddTrait<ReflectionTraitDisplayName>("arm64");
		arm64Property->AddTrait<ReflectionTraitDescription>("The phones and the tablets. Each processor is compiled and adds its code to the APK; a build is refused "
		                                                    "without any");
		ReflectionProperty* x86_64Property = HOD_PROPERTY(_x86_64);
		x86_64Property->AddTrait<ReflectionTraitDisplayName>("x86_64");
		x86_64Property->AddTrait<ReflectionTraitDescription>("The emulator of a PC, some Chromebooks");
	}

	DESCRIBE_REFLECTED_CLASS(AndroidAbiSettings)
	{
		HOD_PROPERTY(_development);
		HOD_PROPERTY(_shipping);
	}

	DESCRIBE_REFLECTED_CLASS(AbiSettings)
	{
		HOD_TRAIT(ReflectionTraitTabs); // One by platform

		HOD_PROPERTY(_android)->AddTrait<ReflectionTraitColumns>(); // Its configs side by side
	}

	DESCRIBE_REFLECTED_CLASS(BuildSettings)
	{
		HOD_PROPERTY(_abi)->AddTrait<ReflectionTraitDescription>("The processors the game is built for");

		ReflectionProperty* validationLayersProperty = HOD_PROPERTY(_validationLayers);
		validationLayersProperty->AddTrait<ReflectionTraitDevelopmentOnly>();
		validationLayersProperty->AddTrait<ReflectionTraitLocal>(); // Who looks for an error of rendering turns it on, not the team
		validationLayersProperty->AddTrait<ReflectionTraitDescription>("The graphics API's validation, delivered with the game and on from its start: what it reports is "
		                                                               "written with what the game does. Slower, and a bigger build (23 MB for each processor on "
		                                                               "Android). Not on macOS");
	}

	/// @brief
	/// @return
	Vector<String> AndroidConfigAbiSettings::GetAbis() const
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
	AndroidAbiSettings::AndroidAbiSettings()
	{
		_development._x86_64 = true;
	}

	/// @brief
	/// @param config
	/// @return
	const AndroidConfigAbiSettings& AndroidAbiSettings::Get(Config config) const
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

	/// @brief
	/// @param config
	/// @return
	bool BuildSettings::HasValidationLayers(Config config) const
	{
		return _validationLayers && config == Config::Development;
	}
}
