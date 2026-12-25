#pragma once
#include "HodEngine/Editor/Export.hpp"

#include "HodEngine/Editor/Build/BuildJob.hpp"

#include <cstdint>

namespace hod::inline editor
{
	/// @brief The project's modules built for the editor (see BuildJob): its CMakeLists generated, configured, built (see
	/// Project::GenerateProjectCMakeLists, ConfigureProjectModules, BuildProjectModules). By the missing project module modal when the project opens,
	/// by Hot Reload (see Editor::StartHotReload)
	class HOD_EDITOR_API ProjectModulesBuild : public BuildJob
	{
	public:
		ProjectModulesBuild();

	protected:
		void ExecuteSteps() override;

	private:
		uint32_t _prepareStep = 0; // Its CMakeLists
		uint32_t _configureStep = 0;
		uint32_t _buildStep = 0;
	};
}
