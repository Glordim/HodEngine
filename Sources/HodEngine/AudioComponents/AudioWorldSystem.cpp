#include "HodEngine/AudioComponents/Pch.hpp"
#include "HodEngine/AudioComponents/AudioWorldSystem.hpp"
#include "HodEngine/AudioComponents/Components/AudioSourceComponent.hpp"

#include <HodEngine/Game/World.hpp>


namespace hod::inline audio
{
	const game::WorldSystemType& AudioWorldSystem::GetType()
	{
		static const game::WorldSystemType type {"Audio", +[](game::World& world) -> game::WorldSystem* {
			return DefaultAllocator::GetInstance().New<AudioWorldSystem>(world);
		}};
		return type;
	}

	AudioWorldSystem::AudioWorldSystem(game::World& world)
	: game::WorldSystem(world)
	{
		EnableChangeLog();
	}

	AudioWorldSystem* AudioWorldSystem::Get(const game::World& world)
	{
		return static_cast<AudioWorldSystem*>(world.FindSystem(GetType()));
	}

	void AudioWorldSystem::OnSynchronize()
	{
		ForEachChange(
			[](Component& component, ChangeKind kind)
			{
				if (kind == ChangeKind::Activation && component.GetReflectionDescriptorV().IsCompatible(AudioSourceComponent::GetReflectionDescriptor()))
				{
					static_cast<AudioSourceComponent&>(component).SynchronizeActivation(); // Several times: the same state
				}
			});
	}
}
