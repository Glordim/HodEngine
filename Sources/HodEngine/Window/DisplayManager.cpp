#include "HodEngine/Window/Pch.hpp"
#include "HodEngine/Window/DisplayManager.hpp"

namespace hod::inline window
{
	_SingletonConstructor(DisplayManager) {}

	Window* DisplayManager::GetMainWindow() const
	{
		return _mainWindow;
	}

	/// @brief
	/// @param name
	/// @param identifier
	void DisplayManager::SetApplicationIdentity(const String& name, const String& identifier)
	{
		_applicationName = name;
		_applicationIdentifier = identifier;
	}

	/// @brief
	/// @return
	const char* DisplayManager::GetApplicationName() const
	{
		return _applicationName.Empty() ? "Hod Engine" : _applicationName.CStr();
	}

	/// @brief
	/// @return
	const char* DisplayManager::GetApplicationIdentifier() const
	{
		return _applicationIdentifier.Empty() ? "HodEngine" : _applicationIdentifier.CStr();
	}
}
