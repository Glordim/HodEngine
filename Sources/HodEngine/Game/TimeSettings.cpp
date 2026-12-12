#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/TimeSettings.hpp"

#include <HodEngine/Core/Math.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp>
#include <HodEngine/GameSystems/ProjectSettings/ProjectSettingsManager.hpp>

namespace hod::inline game
{
	DESCRIBE_REFLECTED_CLASS(TimeSettings)
	{
		HOD_PROPERTY(_fixedStepsPerSecond)
			->AddTrait<ReflectionTraitDescription>("The rate of the physics and of OnFixedUpdate, the whole game's. To set early in the project: changing it changes how the physics "
		                                           "behaves (bounces, joints, fast objects), what the code does by step without scaling it by the step's duration, and the CPU cost");
		HOD_PROPERTY(_maxDeltaTime)
			->AddTrait<ReflectionTraitDescription>("In seconds, the most the game advances in a frame: it doesn't jump after a freeze or a breakpoint. It bounds the fixed steps "
		                                           "caught up in a frame too: at a lower frame rate (10 FPS for 0.1), the game slows down");
	}

	/// @brief
	/// @return
	const TimeSettings* TimeSettings::Get()
	{
		ProjectSettingsManager* projectSettingsManager = ProjectSettingsManager::GetInstance();
		return projectSettingsManager != nullptr ? projectSettingsManager->Get<TimeSettings>() : nullptr;
	}

	/// @brief
	/// @return
	float TimeSettings::GetFixedTimestep() const
	{
		return 1.0f / static_cast<float>(Max(_fixedStepsPerSecond, 1u));
	}

	/// @brief
	/// @return
	float TimeSettings::GetMaxDeltaTime() const
	{
		return Max(_maxDeltaTime, 0.01f);
	}
}
