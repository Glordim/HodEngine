#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/StartupSettings.hpp"

#include <HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

namespace hod::inline game
{
	DESCRIBE_REFLECTED_CLASS(StartupSettings)
	{
		HOD_PROPERTY(_scene)->AddTrait<ReflectionTraitDescription>("The scene the game starts on, loaded in the background once it is launched (the window shown "
		                                                           "meanwhile). Also set by \"Set as startup scene\" in the asset browser. A build is refused without one");
	}

	/// @brief
	/// @return
	const StartupSettings* StartupSettings::Get()
	{
		ProjectSettingsManager* projectSettingsManager = ProjectSettingsManager::GetInstance();
		return projectSettingsManager != nullptr ? projectSettingsManager->Get<StartupSettings>() : nullptr;
	}
}
