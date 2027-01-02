#include "HodEngine/Audio/Pch.hpp"
#include <HodEngine/Core/Module.hpp>
#include "HodEngine/Audio/PlatformAudioManager.hpp"

#include <HodEngine/Core/Memory/MemoryOperator.hpp>

REDIRECT_NEW_DELETE_OPERATOR_TO_MEMORY_MANAGER

namespace hod::inline audio
{
	/// @brief The platform's audio device (its components are AudioComponents')
	HOD_STARTUP_MODULE(Audio, registration)
	{
		PlatformAudioManager::CreateInstance();
		registration.AddUnregister(
			[]()
			{
				PlatformAudioManager::GetInstance()->Terminate(); // Before: the device may be calling it from its own thread
				PlatformAudioManager::DestroyInstance();
			});
		return PlatformAudioManager::GetInstance()->Initialize();
	}
}
