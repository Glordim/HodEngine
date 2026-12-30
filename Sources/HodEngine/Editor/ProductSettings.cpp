#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/ProductSettings.hpp"

#include <HodEngine/GameSystems/ProductIdentity.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

#include <HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp>

namespace hod::inline editor
{
	DESCRIBE_REFLECTED_CLASS(ProductVersion)
	{
		HOD_PROPERTY(_major);
		HOD_PROPERTY(_minor);
		HOD_PROPERTY(_patch);
	}

	DESCRIBE_REFLECTED_CLASS(ProductSettings)
	{
		HOD_PROPERTY(_name)->AddTrait<ReflectionTraitDescription>("The game's name as the players read it: the title of its window, its label on Android. A build "
		                                                          "is refused without one");
		HOD_PROPERTY(_identifier)
			->AddTrait<ReflectionTraitDescription>("What the systems know the game by, a reverse domain name (com.studio.game): its applicationId on Android, its "
			                                       "app id on Linux. An Android build is refused without one");
		HOD_PROPERTY(_company)->AddTrait<ReflectionTraitDescription>("Who makes it, optional: shown in its executable's properties on Windows");
		HOD_PROPERTY(_version)->AddTrait<ReflectionTraitDescription>("Its version as the players read it, major.minor.patch");
		HOD_PROPERTY(_buildNumber)
			->AddTrait<ReflectionTraitDescription>("To grow at each build delivered: Android refuses an update whose number isn't greater (its versionCode, at "
			                                       "least 1); the 4th number of its version on Windows");
	}

	/// @brief
	/// @return
	const ProductSettings* ProductSettings::Get()
	{
		ProjectSettingsManager* projectSettingsManager = ProjectSettingsManager::GetInstance();
		return projectSettingsManager != nullptr ? projectSettingsManager->Get<ProductSettings>() : nullptr;
	}

	/// @brief
	/// @param identity
	void ProductSettings::FillIdentity(ProductIdentity& identity) const
	{
		identity._name = _name;
		identity._identifier = _identifier;
		identity._company = _company;
		identity._majorVersion = _version._major;
		identity._minorVersion = _version._minor;
		identity._patchVersion = _version._patch;
		identity._buildNumber = _buildNumber;
	}
}
