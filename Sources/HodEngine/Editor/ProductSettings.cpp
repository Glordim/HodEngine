#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/ProductSettings.hpp"

#include <HodEngine/GameSystems/ProductIdentity.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

#include <HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitPlaceholder.hpp>

#include <cctype>
#include <cstring>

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
		HOD_PROPERTY(_name)->AddTrait<ReflectionTraitDescription>("The game's name as the players read it: the title of its window, the name of its executable "
		                                                          "(unless Executable Name gives one), its label on Android. A build is refused without one");
		ReflectionProperty* executableNameProperty = HOD_PROPERTY(_executableName);
		executableNameProperty->AddTrait<ReflectionTraitDescription>("The file name of its executable, without extension (Windows, Linux, macOS). Empty: its "
		                                                             "name, without the characters a file name can't have, shown greyed");
		executableNameProperty->AddTrait<ReflectionTraitPlaceholder>(&ProductSettings::GetExecutableName); // What empty gives
		HOD_PROPERTY(_identifier)
			->AddTrait<ReflectionTraitDescription>("What the systems know the game by, a reverse domain name (com.studio.game): its applicationId on Android, its "
			                                       "app id on Linux. An Android build is refused without one");
		HOD_PROPERTY(_company)->AddTrait<ReflectionTraitDescription>("Who makes it, optional: shown in its executable's tooltip on Windows, not in its properties");
		HOD_PROPERTY(_version)->AddTrait<ReflectionTraitDescription>("Its version as the players read it, major.minor.patch: in its executable's properties on "
		                                                             "Windows, each number 65535 at most there. It grows at each build given to the players: Android "
		                                                             "refuses an update whose version isn't greater, major 2099 at most, minor and patch 999 at most there");
	}

	/// @brief
	/// @return
	uint32_t ProductVersion::GetAndroidVersionCode() const
	{
		if (_major > 2099 || _minor > 999 || _patch > 999)
		{
			return 0;
		}
		return _major * 1000000 + _minor * 1000 + _patch;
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
	}

	/// @brief
	/// @return
	String ProductSettings::GetExecutableName() const
	{
		return MakeFileName(_executableName.Empty() ? _name : _executableName);
	}

	/// @brief
	/// @param name
	/// @return
	String ProductSettings::MakeFileName(const String& name)
	{
		String fileName;
		fileName.Reserve(name.Length());
		for (char character : name)
		{
			const unsigned char byte = static_cast<unsigned char>(character);
			if (byte < 0x20 || byte == 0x7F || std::strchr("<>:\"/\\|?*", character) != nullptr)
			{
				continue;
			}
			fileName.PushBack(character); // The bytes of UTF-8 kept: accents are valid
		}

		uint32_t begin = 0;
		uint32_t end = fileName.Length();
		while (begin < end && (fileName[begin] == ' ' || fileName[begin] == '.'))
		{
			++begin;
		}
		while (end > begin && (fileName[end - 1] == ' ' || fileName[end - 1] == '.'))
		{
			--end;
		}
		fileName = fileName.SubStr(begin, end - begin);

		// Windows takes a device for these names, whatever follows their first dot: "Con.exe" is the console
		const uint32_t stemEnd = fileName.Find('.');
		const String   stem = fileName.SubStr(0, stemEnd == String::Npos ? fileName.Length() : stemEnd);
		const char*    deviceNames[] = {"CON",  "PRN",  "AUX",  "NUL",  "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7",
		                                "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
		for (const char* deviceName : deviceNames)
		{
			if (stem.Length() != std::strlen(deviceName))
			{
				continue;
			}
			bool same = true;
			for (uint32_t index = 0; index < stem.Length(); ++index)
			{
				same &= std::toupper(static_cast<unsigned char>(stem[index])) == deviceName[index];
			}
			if (same)
			{
				fileName.Insert(stem.Length(), 1, '_');
				break;
			}
		}
		return fileName;
	}
}
