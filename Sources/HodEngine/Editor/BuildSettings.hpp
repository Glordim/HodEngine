#pragma once
#include "HodEngine/Editor/Export.hpp"

#include "HodEngine/Editor/Cooker/Cooker.hpp"

#include <HodEngine/GameSystems/ProjectSettings/ProjectSettings.hpp>

#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/Vector.hpp>

namespace hod::inline editor
{
	/// @brief The ABIs of an APK in one config
	class HOD_EDITOR_API AndroidConfigAbiSettings final
	{
		REFLECTED_CLASS_NO_VIRTUAL(AndroidConfigAbiSettings)

	public:
		/// @brief As Android names them (arm64-v8a, x86_64); empty if none is chosen: its build is refused
		Vector<String> GetAbis() const;

	public:
		bool _arm64 = true;   // The devices
		bool _x86_64 = false; // The emulator of a PC, some Chromebooks
	};

	/// @brief The ABIs of an APK, each config on its own
	class HOD_EDITOR_API AndroidAbiSettings final
	{
		REFLECTED_CLASS_NO_VIRTUAL(AndroidAbiSettings)

	public:
		/// @brief Development for the emulator too, Shipping for the devices only
		AndroidAbiSettings();

		/// @param config Config::Development or Config::Shipping
		const AndroidConfigAbiSettings& Get(Config config) const;

	public:
		AndroidConfigAbiSettings _development;
		AndroidConfigAbiSettings _shipping;
	};

	/// @brief The processors the game is built for, each platform on its own. Only those with a choice: a desktop platform is built for the processor
	/// of the editor, the only one the engine is installed for
	class HOD_EDITOR_API AbiSettings final
	{
		REFLECTED_CLASS_NO_VIRTUAL(AbiSettings)

	public:
		AndroidAbiSettings _android;
	};

	/// @brief How the project is built into an application (see ApplicationBuild): project settings of the editor's,
	/// as ProductSettings (registered by the Project, edited in Edit > Project Settings or File > Build > Build Settings, their file not delivered).
	class HOD_EDITOR_API BuildSettings : public ProjectSettings
	{
		REFLECTED_CLASS(BuildSettings, ProjectSettings)

	public:
		/// @return nullptr without a ProjectSettingsManager, or before the Project registers it
		static const BuildSettings* Get();

		/// @brief Whether the game has the graphics API's validation: its layer delivered with it (Vulkan's; D3D12's is the system's) and on from its
		/// start, graved in its executable (see Project::GenerateBuildSettings), on every platform but macOS (Metal's is Xcode's). Never in Shipping, the
		/// engine has none there
		bool HasValidationLayers(Config config) const;

	public:
		AbiSettings _abi;
		bool        _validationLayers = false; // Local (see ReflectionTraitLocal), see HasValidationLayers
	};
}
