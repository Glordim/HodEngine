#pragma once
#include "HodEngine/AudioComponents/Export.hpp"

#include <HodEngine/Game/WorldSystem.hpp>

namespace hod::inline audio
{
	class AudioSourceComponent;

	/// @brief The sound of a game::World: pauses and resumes its audio sources as they stop and start being in effect
	class HOD_AUDIO_COMPONENTS_API AudioWorldSystem : public game::WorldSystem
	{
	public:
		explicit AudioWorldSystem(game::World& world);

	public:
		static const game::WorldSystemType& GetType();

		/// @return nullptr if the world has no sound (the Audio module isn't registered)
		static AudioWorldSystem* Get(const game::World& world);

		/// @brief The sources that started or stopped being in effect (its world's log, World::RecordChange)
		void OnSynchronize() override;
	};
}
