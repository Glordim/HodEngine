#pragma once
#include "HodEngine/Editor/Export.hpp"

#include "HodEngine/Editor/Cooker/Cooker.hpp"

#include <HodEngine/GameSystems/ProjectSettings/ProjectSettings.hpp>

#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/Vector.hpp>

namespace hod::inline editor
{
	/// @brief How the game is built for Android in one config
	class HOD_EDITOR_API AndroidConfigBuildSettings final
	{
		REFLECTED_CLASS_NO_VIRTUAL(AndroidConfigBuildSettings)

	public:
		/// @brief The ABIs of its APK, as Android names them (arm64-v8a, x86_64); empty if none is chosen: its build is refused
		Vector<String> GetAbis() const;

	public:
		bool _arm64 = true;   // The devices
		bool _x86_64 = false; // The emulator of a PC, some Chromebooks
	};

	/// @brief How the game is built for Android, each config on its own
	class HOD_EDITOR_API AndroidBuildSettings final
	{
		REFLECTED_CLASS_NO_VIRTUAL(AndroidBuildSettings)

	public:
		/// @brief Development for the emulator too, Shipping for the devices only
		AndroidBuildSettings();

		/// @param config Config::Development or Config::Shipping
		const AndroidConfigBuildSettings& Get(Config config) const;

	public:
		AndroidConfigBuildSettings _development;
		AndroidConfigBuildSettings _shipping;
	};

	/// @brief How the project is built into an application (see ApplicationBuild), for each platform in each config: project settings of the editor's,
	/// as ProductSettings (registered by the Project, edited in Edit > Project Settings or File > Build > Build Settings, their file not delivered).
	/// Only what can be chosen is there: a desktop platform is built for the processor of the editor, the only one the engine is installed for
	class HOD_EDITOR_API BuildSettings : public ProjectSettings
	{
		REFLECTED_CLASS(BuildSettings, ProjectSettings)

	public:
		/// @return nullptr without a ProjectSettingsManager, or before the Project registers it
		static const BuildSettings* Get();

	public:
		AndroidBuildSettings _android;
	};
}
