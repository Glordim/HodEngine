#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/ImGui/Window/Modal.hpp>
#include <HodEngine/Editor/Project.hpp>
#include <HodEngine/Editor/Build/ProjectModulesBuild.hpp>

namespace hod::inline editor
{
	class EditorReflectedObject;

	/// @brief 
	class HOD_EDITOR_API MissingProjectModuleModal : public Modal
	{
		REFLECTED_CLASS(MissingProjectModuleModal, Window)

	public:

					MissingProjectModuleModal();

	public:

		bool		Draw() override;
		void		DrawContent() override;

	private:

		bool		_generationStarted = false;

		Vector<String> _pluginsDisabledSinceLastBuild; // Shown if the build fails (see Project::GetPluginsDisabledSinceLastBuild)

		ProjectModulesBuild _build; // Waited for before the modal goes
	};
}
