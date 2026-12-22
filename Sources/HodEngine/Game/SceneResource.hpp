#pragma once
#include "HodEngine/Game/Export.hpp"

#include <HodEngine/GameSystems/Resource/Resource.hpp>
#include "HodEngine/Game/Scene.hpp"

namespace hod::inline game
{
	/// @brief 
	class HOD_GAME_API SceneResource : public Resource
	{
		REFLECTED_CLASS(SceneResource, Resource)

	public:
		/// @brief See Resource::SoftReferenceOnly
		static constexpr bool SoftReferenceOnly = true;

						SceneResource() = default;
						SceneResource(const SceneResource&) = delete;
						SceneResource(SceneResource&&) = delete;
						~SceneResource() override;

		SceneResource&	operator=(const SceneResource&) = delete;
		SceneResource&	operator=(SceneResource&&) = delete;

	public:

		bool			Initialize(const ResourceContainer& resourceContainer) override;

		Scene*			CreateScene();
		/// @brief Out of a world, its mandatory references given, not loaded (see Scene::DeserializeFromDocument): from any thread
		Scene*			CreateScene(Vector<const ResourceRefBase*>& mandatoryReferences);

	private:

		Document		_document;
	};
}
