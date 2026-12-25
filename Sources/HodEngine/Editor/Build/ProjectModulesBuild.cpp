#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Build/ProjectModulesBuild.hpp"

#include "HodEngine/Editor/Project.hpp"

namespace hod::inline editor
{
	/// @brief
	ProjectModulesBuild::ProjectModulesBuild()
	{
		_prepareStep = AddStep("Prepare");
		_configureStep = AddStep("Configure");
		_buildStep = AddStep("Build");
	}

	/// @brief
	void ProjectModulesBuild::ExecuteSteps()
	{
		const Project& project = *Project::GetInstance();
		if (RunStep(_prepareStep, [&project]() { return project.GenerateProjectCMakeLists(); }) &&
		    RunStep(_configureStep, [&project]() { return project.ConfigureProjectModules(); }))
		{
			RunStep(_buildStep, [&project]() { return project.BuildProjectModules(); });
		}
	}
}
