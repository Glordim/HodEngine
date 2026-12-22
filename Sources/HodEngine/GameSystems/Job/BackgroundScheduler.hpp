#pragma once
#include "HodEngine/GameSystems/Export.hpp"
#include "HodEngine/GameSystems/Job/BackgroundJob.hpp"

#include <HodEngine/Core/Singleton.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace hod::inline gamesystems
{
	/// @brief The engine's threads for what may last (loads, imports, cooks, builds): a few, of a low priority, started by the first job pushed, taking the
	/// jobs queued by priority (BackgroundJob::Priority). Apart from the JobScheduler, whose threads do the work of a frame, all of them taken by it.
	///
	/// Nothing waits for a busy thread: who waits for a job still queued runs it itself (Wait). A job never runs under the scheduler's lock, so it may push
	/// and wait for others; the scheduler's lock may be taken under another one (the ResourceManager's), never the reverse. One lock and two conditions
	/// for all the jobs, nothing per job.
	///
	/// From any thread
	class HOD_GAME_SYSTEMS_API BackgroundScheduler : public Singleton<BackgroundScheduler>
	{
		friend class Singleton<BackgroundScheduler>;
		friend class hod::Allocator;

	public:
		/// @brief The threads at most by default (see GetDefaultThreadCount)
		static constexpr uint32_t DefaultMaxThreadCount = 4;

	public:
		/// @brief Half of the cores of this machine, DefaultMaxThreadCount at most
		static uint32_t GetDefaultThreadCount();

		/// @brief Before the first job is pushed, which starts the threads: the editor takes more, for its imports and cooks
		void     SetThreadCount(uint32_t count);
		uint32_t GetThreadCount() const;

		/// @brief Queued after the others of its priority. Idle, done or canceled: pushed again once over
		void Push(BackgroundJob& job, BackgroundJob::Priority priority);
		/// @brief Still queued: removed, never run (Canceled, deleted if it is auto deleted)
		/// @return false if it isn't queued anymore: running, it goes on
		bool Cancel(BackgroundJob& job);
		/// @brief Until it is done or canceled: still queued, run now by this thread. Not for an auto deleted one, nor from its own Execute
		void Wait(BackgroundJob& job);

	protected:
		BackgroundScheduler();
		/// @brief What is queued is canceled, what is running finishes, then the threads stop
		~BackgroundScheduler() override;

	private:
		/// @brief The jobs of one priority, the first one pushed first
		struct Queue
		{
			Vector<BackgroundJob*> _jobs;
			uint32_t               _first = 0; // The ones before it are taken already
		};

	private:
		/// @brief The first one of the highest priority, out of the queue. Locked
		BackgroundJob* PopNext();
		/// @brief Out of the queue. Locked
		/// @return false if it isn't queued
		bool           Remove(BackgroundJob& job);
		/// @brief Out of the queue: run, the lock released meanwhile
		void           Run(BackgroundJob& job, std::unique_lock<std::mutex>& lock);
		static void    Delete(BackgroundJob& job);

		/// @brief Locked
		void       StartThreads();
		static int RunThread(void* scheduler);

	private:
		mutable std::mutex      _mutex;
		std::condition_variable _queuedCondition; // A job queued, or the scheduler destroyed
		std::condition_variable _overCondition;   // A job done or canceled
		Queue                   _queues[static_cast<uint32_t>(BackgroundJob::Priority::Count)];
		uint32_t                _queuedCount = 0;

		uint32_t        _threadCount = GetDefaultThreadCount();
		Vector<Thread*> _threads; // Started by the first job
		bool            _stopping = false;
	};
}
