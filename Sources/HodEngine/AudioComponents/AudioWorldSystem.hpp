#pragma once
#include "HodEngine/AudioComponents/Export.hpp"

#include <HodEngine/Game/WorldSystem.hpp>

#include <cstdint>

namespace hod::inline audio
{
	class AudioSourceComponent;

	/// @brief The sound of a game::World: pauses and resumes its audio sources as they stop and start being in effect
	class HOD_AUDIO_COMPONENTS_API AudioWorldSystem : public game::WorldSystem
	{
	public:
		using game::WorldSystem::WorldSystem;

	public:
		static const game::WorldSystemType& GetType();

		/// @return nullptr if the world has no sound (the Audio module isn't registered)
		static AudioWorldSystem* Get(const game::World& world);

		/// @brief From its construction to its destruction, in effect or not
		void AddSource(AudioSourceComponent* source);
		void RemoveSource(AudioSourceComponent* source);

		void OnSynchronize() override;

	private:
		Vector<AudioSourceComponent*> _sources;
		uint64_t                      _lastSyncTick = 0;
	};
}
