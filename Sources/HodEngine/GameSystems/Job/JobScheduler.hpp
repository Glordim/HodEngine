#pragma once
#include "HodEngine/GameSystems/Export.hpp"

#include "HodEngine/Core/Singleton.hpp"

#include <stdint.h>
#include <atomic>

namespace enki
{
	class TaskScheduler;
}

namespace hod::inline gamesystems
{
	class Job;

	/// @brief The work of a frame, spread over the cores (enkiTS): pushed then waited for in the frame, waiting running other jobs meanwhile. What may
	/// last or wait (a load, an import, a build) is a BackgroundJob, the BackgroundScheduler's
	class HOD_GAME_SYSTEMS_API JobScheduler : public Singleton<JobScheduler>
	{
		friend class Singleton<JobScheduler>;
		friend class hod::Allocator;

	public:
		bool Init();

		void Push(Job* job);
		void Wait();

		void MarkForCleanup(Job* job);
		void CleanupCompleted();

	protected:
		JobScheduler();
		~JobScheduler();

	private:
		enki::TaskScheduler* _frameScheduler = nullptr;

		std::atomic<Job*> _completedHead = nullptr;
	};
}
