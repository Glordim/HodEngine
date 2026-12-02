#pragma once
#include "HodEngine/Audio/AudioResource.hpp"
#include "HodEngine/AudioComponents/Export.hpp"

#include "HodEngine/Game/Component.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"

#include <HodEngine/Audio/AudioManager.hpp>

namespace hod::inline audio
{
	//-----------------------------------------------------------------------------
	//! @brief		
	//-----------------------------------------------------------------------------
	class HOD_AUDIO_COMPONENTS_API AudioSourceComponent : public Component
	{
		REFLECTED_CLASS(AudioSourceComponent, Component)

	public:

							AudioSourceComponent() = default;
							AudioSourceComponent(const AudioSourceComponent&) = delete;
							AudioSourceComponent(AudioSourceComponent&&) = delete;
							~AudioSourceComponent() override = default;

		void				operator=(const AudioSourceComponent&) = delete;
		void				operator=(AudioSourceComponent&&) = delete;

		void				OnConstruct() override;
		void				OnStart() override;
		void				OnDestruct() override;

	private:

		friend class AudioWorldSystem;

		/// @brief Its sound paused while it isn't in effect (nothing plays in the editor: started by OnStart)
		void				SynchronizeActivation();

	private:

		ResourceRef<AudioResource>	_audioResource;
		bool						_loop = true;

		AudioManager::PlayingId _playingId = AudioManager::InvalidPlayingId;
	};
}
