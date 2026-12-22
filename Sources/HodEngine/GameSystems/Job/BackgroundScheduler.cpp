#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/GameSystems/Job/BackgroundScheduler.hpp"

#include <HodEngine/Core/Assert.hpp>
#include <HodEngine/Core/Math.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/SystemInfo.hpp>

namespace hod::inline gamesystems
{
	/// @brief
	BackgroundScheduler::BackgroundScheduler() = default;

	/// @brief
	BackgroundScheduler::~BackgroundScheduler()
	{
		Vector<BackgroundJob*> canceledToDelete;
		{
			std::scoped_lock lock(_mutex);
			for (BackgroundJob* job = PopNext(); job != nullptr; job = PopNext())
			{
				if (job->_autoDelete) // Read before it is Canceled: its owner may delete it then
				{
					canceledToDelete.PushBack(job);
				}
				job->_state = BackgroundJob::State::Canceled;
			}
			_stopping = true;
		}
		_queuedCondition.notify_all();
		_overCondition.notify_all();

		for (BackgroundJob* job : canceledToDelete)
		{
			Delete(*job);
		}
		for (Thread* thread : _threads) // Once what they run is done
		{
			thread->Join();
			DefaultAllocator::GetInstance().Delete(thread);
		}
		_threads.Clear();
	}

	/// @brief
	/// @return
	uint32_t BackgroundScheduler::GetDefaultThreadCount()
	{
		return Clamp(SystemInfo::GetLogicalCoreCount() / 2, 1u, DefaultMaxThreadCount);
	}

	/// @brief
	/// @param count
	void BackgroundScheduler::SetThreadCount(uint32_t count)
	{
		std::scoped_lock lock(_mutex);
		if (_threads.Empty() == false)
		{
			OUTPUT_ERROR("BackgroundScheduler::SetThreadCount: its threads are started already, it keeps its {}", _threadCount);
			return;
		}
		_threadCount = Max(count, 1u);
	}

	/// @brief
	/// @return
	uint32_t BackgroundScheduler::GetThreadCount() const
	{
		std::scoped_lock lock(_mutex);
		return _threadCount;
	}

	/// @brief
	/// @param job
	/// @param priority
	void BackgroundScheduler::Push(BackgroundJob& job, BackgroundJob::Priority priority)
	{
		{
			std::scoped_lock           lock(_mutex);
			const BackgroundJob::State state = job._state;
			if (state == BackgroundJob::State::Queued || state == BackgroundJob::State::Running)
			{
				Assert(false); // Pushed again before it is over
				return;
			}
			Assert(_stopping == false);

			job._priority = priority;
			job._state = BackgroundJob::State::Queued;
			_queues[static_cast<uint32_t>(priority)]._jobs.PushBack(&job);
			++_queuedCount;
			StartThreads();
		}
		_queuedCondition.notify_one();
	}

	/// @brief
	/// @param job
	/// @return
	bool BackgroundScheduler::Cancel(BackgroundJob& job)
	{
		bool autoDelete = false;
		{
			std::scoped_lock lock(_mutex);
			if (Remove(job) == false)
			{
				return false;
			}
			autoDelete = job._autoDelete; // Read before it is Canceled: its owner may delete it then
			job._state = BackgroundJob::State::Canceled;
		}
		_overCondition.notify_all();

		if (autoDelete)
		{
			Delete(job);
		}
		return true;
	}

	/// @brief
	/// @param job
	void BackgroundScheduler::Wait(BackgroundJob& job)
	{
		std::unique_lock lock(_mutex);
		if (Remove(job))
		{
			Run(job, lock);
			return;
		}
		_overCondition.wait(lock,
		                    [&job]()
		                    {
								const BackgroundJob::State state = job._state;
								return state != BackgroundJob::State::Queued && state != BackgroundJob::State::Running;
							});
	}

	/// @brief
	/// @return
	BackgroundJob* BackgroundScheduler::PopNext()
	{
		for (Queue& queue : _queues)
		{
			if (queue._first == queue._jobs.Size())
			{
				continue;
			}

			BackgroundJob* job = queue._jobs[queue._first];
			++queue._first;
			if (queue._first == queue._jobs.Size())
			{
				queue._jobs.Clear();
				queue._first = 0;
			}
			else if (queue._first >= 64 && queue._first * 2 >= queue._jobs.Size()) // What is taken already isn't moved at each one taken
			{
				queue._jobs.Erase(0, queue._first);
				queue._first = 0;
			}
			--_queuedCount;
			return job;
		}
		return nullptr;
	}

	/// @brief
	/// @param job
	/// @return
	bool BackgroundScheduler::Remove(BackgroundJob& job)
	{
		if (job._state != BackgroundJob::State::Queued)
		{
			return false;
		}

		Queue& queue = _queues[static_cast<uint32_t>(job._priority.load())];
		for (uint32_t index = queue._first; index < queue._jobs.Size(); ++index)
		{
			if (queue._jobs[index] == &job)
			{
				queue._jobs.Erase(index);
				if (queue._first == queue._jobs.Size())
				{
					queue._jobs.Clear();
					queue._first = 0;
				}
				--_queuedCount;
				return true;
			}
		}
		Assert(false); // Queued, not in the queue of its priority
		return false;
	}

	/// @brief
	/// @param job
	/// @param lock
	void BackgroundScheduler::Run(BackgroundJob& job, std::unique_lock<std::mutex>& lock)
	{
		job._state = BackgroundJob::State::Running;
		const bool autoDelete = job._autoDelete;
		lock.unlock();

		job.Execute();

		if (autoDelete)
		{
			Delete(job); // Nobody waits for it
			lock.lock();
		}
		else
		{
			lock.lock();
			job._state = BackgroundJob::State::Done; // The last time it is touched: its owner may delete it once it sees it
		}
		_overCondition.notify_all();
	}

	/// @brief
	/// @param job
	void BackgroundScheduler::Delete(BackgroundJob& job)
	{
		DefaultAllocator::GetInstance().Delete(&job);
	}

	/// @brief
	void BackgroundScheduler::StartThreads()
	{
		if (_threads.Empty() == false || _stopping)
		{
			return;
		}
		for (uint32_t index = 0; index < _threadCount; ++index)
		{
			Thread* thread = DefaultAllocator::GetInstance().New<Thread>();
			thread->Start(&BackgroundScheduler::RunThread, this, Thread::Priority::Low, "Background");
			_threads.PushBack(thread);
		}
	}

	/// @brief
	/// @param scheduler
	/// @return
	int BackgroundScheduler::RunThread(void* scheduler)
	{
		BackgroundScheduler& self = *static_cast<BackgroundScheduler*>(scheduler);
		std::unique_lock     lock(self._mutex);
		while (true)
		{
			self._queuedCondition.wait(lock, [&self]() { return self._stopping || self._queuedCount != 0; });
			BackgroundJob* job = self.PopNext();
			if (job == nullptr) // Stopping, nothing queued anymore
			{
				return 0;
			}
			self.Run(*job, lock);
		}
	}
}
