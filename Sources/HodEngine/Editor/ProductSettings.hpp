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
		/// @brief The integer Android orders the versions by, its versionCode: 1.2.3 gives 1002003
		/// @return 0 if it can't give one: 0.0.0 (Android's is at least 1), a minor or a patch over 999, a major over 2099 (Google Play's limit,
		/// 2100000000)
		uint32_t GetAndroidVersionCode() const;

	public:
		uint32_t _major = 0;
		uint32_t _minor = 1;
		uint32_t _patch = 0;
	};

	/// @brief The game's identity as its project holds it (project settings of the editor's, registered by the Project, edited in Edit > Project
	/// Settings): what the players see of it (its window's title, its executable's name, Android's label), what the systems know it by (Wayland's
	/// app id, Android's applicationId, Vulkan's application), its version. The running program knows it as its ProductIdentity: an application's
	/// graved in its executable by its build (Project::GenerateProductSettings, hod_add_product_identity), the file of these settings not delivered;
	/// in the editor the project's, given by FillIdentity. Its build reads it too (its executable's name, its version resource, Android's ids)
	class HOD_EDITOR_API ProductSettings : public ProjectSettings
	{
		REFLECTED_CLASS(ProductSettings, ProjectSettings)

	public:
		/// @return nullptr without a ProjectSettingsManager, or before the Project registers it
		static const ProductSettings* Get();

		/// @brief What the running program knows of it (see ProductIdentity): the game run in the editor knows the project's identity
		void FillIdentity(ProductIdentity& identity) const;

		/// @brief The file name of its executable, without extension: _executableName, otherwise its name made one (see MakeFileName); empty when
		/// there is nothing left. Its build's (hod_add_product_identity): the name of the one running is the system's, the file may have been renamed
		String GetExecutableName() const;
		/// @brief name made a valid file name on every platform: the characters a system refuses removed (<>:"/\|?* and the control ones), no space
		/// nor dot at its ends (Windows refuses them at its end, a dot first hides it elsewhere), a device name of Windows (CON, NUL, COM1...)
		/// followed by '_'; the others kept, spaces and accents included
		static String MakeFileName(const String& name);

	public:
		String         _name;           // As the players read it
		String         _executableName; // Empty: from _name (see GetExecutableName). Its build's only, not in ProductIdentity
		String         _identifier;     // Reverse domain: com.studio.game
		String         _company;        // Optional
		ProductVersion _version;
	};
}
