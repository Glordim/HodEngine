#pragma once
#include "HodEngine/Game/Export.hpp"

#include "HodEngine/Game/SceneResource.hpp"

#include <HodEngine/GameSystems/ProjectSettings/ProjectSettings.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>

namespace hod::inline game
{
	/// @brief How the game starts (project settings registered by Game's runtime module): the scene the application's world loads once it is launched
	/// (Application::InitWorld, World::LoadScene). A build is refused without one (Editor::Build)
	class HOD_GAME_API StartupSettings : public ProjectSettings
	{
		REFLECTED_CLASS(StartupSettings, ProjectSettings)

	public:
		/// @return nullptr when not registered
		static const StartupSettings* Get();

	public:
		// Soft: reading the settings loads nothing, the world loads it in the background
		SoftResourceRef<SceneResource> _scene;
	};
}
