#include "HodEngine/Application/Pch.hpp"
#include "HodEngine/Application/DesktopApplication.hpp"

#include <HodEngine/Core/ArgumentParser.hpp>

namespace hod::inline application
{
	bool DesktopApplication::Run(int argc, char** argv)
	{
		_argc = argc;
		_argv = argv;
		return RunInternal();
	}

	/// @brief Launched with --EnableRhiValidationLayers: the graphics API's validation (off otherwise; not in Shipping, ignored there)
	/// @param rendererConfig
	void DesktopApplication::ConfigureRenderer(RendererConfig& rendererConfig)
	{
		ArgumentParser argumentParser(_argc, _argv);
		rendererConfig._rhiValidationLayers = argumentParser.GetArgument('\0', "EnableRhiValidationLayers") != nullptr;
	}
}
