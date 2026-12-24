#pragma once
#include "HodEngine/GameSystems/Export.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRequest.hpp"

#include <HodEngine/Core/Vector.hpp>

#include <cstdint>
#include <mutex>

namespace hod::inline gamesystems
{
	/// @brief How far a loading of mandatory references is (ResourceRefBase::LoadMandatory), read by another thread while it goes on: a loading screen
	/// (ScenePreload::GetProgress). Each one is counted once it is there or can't be, whatever the thread loading it. Outlives the loading it follows
	class HOD_GAME_SYSTEMS_API ResourceLoadProgress
	{
		friend class ResourceRefBase;

	public:
		/// @return 0 until they are asked for, then the part of them there or that can't be (no UID, failed); 1 once the loading is over
		float Get() const;

		/// @brief 0 again, before another loading. Never while one goes on
		void Reset();

	private:
		/// @brief Asked for: their requests kept until the loading is over (see Finish), each one counted as it is
		void Track(Vector<ResourceRequest>&& requests);
		/// @brief The loading is over: their requests let go of, the references keeping their resources
		void Finish();

	private:
		mutable std::mutex      _mutex;
		Vector<ResourceRequest> _requests;         // Asked for, until the loading is over
		uint32_t                _count = 0;        // All of them
		bool                    _tracked = false;  // Asked for
	};
}
