#pragma once
#include "HodEngine/GameSystems/Export.hpp"

#include <atomic>
#include <cstdint>

namespace hod::inline gamesystems
{
	/// @brief Work that may last (a load, an import, a cook, a build), done in the background by a thread of the BackgroundScheduler, or by who waits for
	/// it (BackgroundScheduler::Wait). Not for the work of a frame, which is the JobScheduler's (Job).
	///
	/// Its owner keeps it until it is done or canceled (its state says so, from any thread), then may push it again; one deleted once done
	/// (SetAutoDelete) is the scheduler's, not touched after it is pushed
	class HOD_GAME_SYSTEMS_API BackgroundJob
	{
		friend class BackgroundScheduler;

	public:
		/// @brief The order of what is queued: High first, Low last, in each the first one pushed first
		enum class Priority : uint8_t
		{
			High,   // Something waits for it, or is about to: a resource needed
			Normal, // To do now, nothing waiting for it: an import, a cook
			Low,    // For later: a resource preloaded

			Count
		};

		enum class State : uint8_t
		{
			Idle,     // Never pushed
			Queued,   // Pushed, not started
			Running,  // By a thread of the scheduler, or by one waiting for it
			Done,     // Execute returned
			Canceled, // Removed from the queue before it started (BackgroundScheduler::Cancel, the scheduler destroyed)
		};

	public:
		BackgroundJob() = default;
		BackgroundJob(const BackgroundJob&) = delete;
		BackgroundJob(BackgroundJob&&) = delete;
		virtual ~BackgroundJob() = default;

		BackgroundJob& operator=(const BackgroundJob&) = delete;
		BackgroundJob& operator=(BackgroundJob&&) = delete;

	public:
		/// @brief From any thread. Done or Canceled: the scheduler doesn't touch it anymore
		State GetState() const;

		/// @brief The one it was last pushed with
		Priority GetPriority() const;

		/// @brief Deleted once done or canceled, by the scheduler, on the thread that ran it (it was made by DefaultAllocator::New). Before it is pushed
		void SetAutoDelete(bool autoDelete);

	protected:
		/// @brief On a thread of the scheduler, or on the one waiting for it; never under the scheduler's lock: it may push and wait for other jobs
		virtual void Execute() = 0;

	private:
		std::atomic<State>    _state = State::Idle;          // Changed under the scheduler's lock only
		std::atomic<Priority> _priority = Priority::Normal; // Changed under the scheduler's lock only
		bool                  _autoDelete = false;
	};
}
