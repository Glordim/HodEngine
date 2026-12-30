#pragma once
#include "HodEngine/Application/Export.hpp"

#include "HodEngine/Application/GraphicApplication.hpp"

#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/Vector.hpp>

namespace hod::inline application
{
	/// @brief
	class HOD_APPLICATION_API DesktopApplication : public GraphicApplication
	{
	public:
		/// @param argc, argv main's: read in UTF-8 (see OS::GetLaunchArguments), _argc and _argv giving them for the whole run
		bool Run(int argc, char** argv);

	protected:
		void ConfigureRenderer(RendererConfig& rendererConfig) override;

	protected:
		int    _argc = 0;
		char** _argv = nullptr; // _arguments' texts, then nullptr as argv

	private:
		Vector<String> _arguments;
		Vector<char*>  _argumentPointers;
	};
}
