#pragma once
#include "HodEngine/Game/Export.hpp"

#include <HodEngine/GameSystems/ProjectSettings/ProjectSettings.hpp>

#include <cstdint>

namespace hod::inline game
{
	/// @brief The time's project settings (registered by Game's runtime module): what the WorldTime of every world of the project starts with, taken
	/// when it is initialized (World::Init: a play in the editor, the application's world)
	class HOD_GAME_API TimeSettings : public ProjectSettings
	{
		REFLECTED_CLASS(TimeSettings, ProjectSettings)

	public:
		/// @return nullptr when not registered
		static const TimeSettings* Get();

		/// @return The duration of a fixed step it gives (see WorldTime::SetFixedTimestep), from _fixedStepsPerSecond (at least 1)
		float GetFixedTimestep() const;

		/// @return The most a frame advances (see WorldTime::SetMaxDeltaTime), from _maxDeltaTime (at least 0.01s: 0 would freeze the worlds)
		float GetMaxDeltaTime() const;

	public:
		// The worlds' fixed steps per second: OnFixedUpdate, the physics' steps
		uint32_t _fixedStepsPerSecond = 120;

		// In seconds, real: after a freeze or a breakpoint the worlds advance by it only. It bounds the fixed steps run in a frame to catch up
		// too (12 by default), slower than that the game slows down
		float _maxDeltaTime = 0.1f;
	};
}
