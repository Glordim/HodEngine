#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/GameSystems/ProjectSettings/ProjectSettings.hpp>

#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/String.hpp>

#include <cstdint>

namespace hod::inline gamesystems
{
	class ProductIdentity;
}

namespace hod::inline editor
{
	/// @brief The version of a product as the players read it, major.minor.patch: numbers, the systems' versions are (Windows', Apple's)
	class HOD_EDITOR_API ProductVersion final
	{
		REFLECTED_CLASS_NO_VIRTUAL(ProductVersion)

	public:
		uint32_t _major = 0;
		uint32_t _minor = 1;
		uint32_t _patch = 0;
	};

	/// @brief The game's identity as its project holds it (project settings of the editor's, registered by the Project, edited in Edit > Project
	/// Settings): what the players see of it (its window's title, Android's label), what the systems know it by (Wayland's app id, Android's
	/// applicationId, Vulkan's application), its version. The running program knows it as its ProductIdentity: an application's graved in its
	/// executable by its build (Project::GenerateProductSettings, hod_add_product_identity), the file of these settings not delivered; in the editor
	/// the project's, given by FillIdentity. Its build reads it too (its version resource, Android's ids)
	class HOD_EDITOR_API ProductSettings : public ProjectSettings
	{
		REFLECTED_CLASS(ProductSettings, ProjectSettings)

	public:
		/// @return nullptr without a ProjectSettingsManager, or before the Project registers it
		static const ProductSettings* Get();

		/// @brief What the running program knows of it (see ProductIdentity): the game run in the editor knows the project's identity
		void FillIdentity(ProductIdentity& identity) const;

	public:
		String         _name;       // As the players read it
		String         _identifier; // Reverse domain: com.studio.game
		String         _company;    // Optional
		ProductVersion _version;
		uint32_t       _buildNumber = 1; // Grows at each build delivered: Android's versionCode (at least 1), the 4th number of Windows' version
	};
}
