#include "HodEngine/Application/Pch.hpp"
#include "HodEngine/Application/DesktopApplication.hpp"

#include <HodEngine/Core/ArgumentParser.hpp>
#include <HodEngine/Core/OS.hpp>

namespace hod::inline application
{
	bool DesktopApplication::Run(int argc, char** argv)
	{
		// In UTF-8 on every platform: Windows gives argv in its ANSI code page (a project's path given to the editor). Writable, as argv
		_arguments = OS::GetLaunchArguments(argc, argv);
		_argumentPointers.Clear();
		for (String& argument : _arguments)
		{
			_argumentPointers.PushBack(argument.Data());
		}
		_argumentPointers.PushBack(nullptr);
		_argc = static_cast<int>(_arguments.Size());
		_argv = _argumentPointers.Data();
		return RunInternal();
	}

	/// @brief Launched with --EnableRhiValidationLayers: the graphics API's validation (otherwise as the game's BuildSettings say; not in Shipping,
	/// ignored there)
	/// @param rendererConfig
	void DesktopApplication::ConfigureRenderer(RendererConfig& rendererConfig)
	{
		ArgumentParser argumentParser(_argc, _argv);
		rendererConfig._rhiValidationLayers |= argumentParser.GetArgument('\0', "EnableRhiValidationLayers") != nullptr;
	}
}
