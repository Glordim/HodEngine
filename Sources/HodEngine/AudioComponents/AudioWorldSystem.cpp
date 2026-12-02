#include "HodEngine/AudioComponents/Pch.hpp"
#include "HodEngine/AudioComponents/AudioWorldSystem.hpp"
#include "HodEngine/AudioComponents/Components/AudioSourceComponent.hpp"

#include <HodEngine/Game/World.hpp>

#include <algorithm>

namespace hod::inline audio
{
	const game::WorldSystemType& AudioWorldSystem::GetType()
	{
		static const game::WorldSystemType type {"Audio", +[](game::World& world) -> game::WorldSystem* {
			return DefaultAllocator::GetInstance().New<AudioWorldSystem>(world);
		}};
		return type;
	}

	AudioWorldSystem* AudioWorldSystem::Get(const game::World& world)
	{
		return static_cast<AudioWorldSystem*>(world.FindSystem(GetType()));
	}

	void AudioWorldSystem::AddSource(AudioSourceComponent* source)
	{
		_sources.PushBack(source);
	}

	void AudioWorldSystem::RemoveSource(AudioSourceComponent* source)
	{
		auto it = std::find(_sources.Begin(), _sources.End(), source);
		if (it != _sources.End())
		{
			_sources.Erase(it);
		}
	}

	void AudioWorldSystem::OnSynchronize()
	{
		uint64_t tick = GetWorld().AdvanceChangeTick();
		for (AudioSourceComponent* source : _sources)
		{
			if (source->GetActivationTick() > _lastSyncTick)
			{
				source->SynchronizeActivation();
			}
		}
		_lastSyncTick = tick;
	}
}
