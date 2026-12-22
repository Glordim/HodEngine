#include <gtest/gtest.h>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/GameSystems/Job/BackgroundJob.hpp>
#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace hod
{
	namespace
	{
		/// @brief Closed until opened, by any thread
		class Gate
		{
		public:
			void Open()
			{
				{
					std::scoped_lock lock(_mutex);
					_open = true;
				}
				_condition.notify_all();
			}

			void Wait()
			{
				std::unique_lock lock(_mutex);
				_condition.wait(lock, [this]() { return _open; });
			}

		private:
			std::mutex              _mutex;
			std::condition_variable _condition;
			bool                    _open = false;
		};

		/// @brief Runs what it is given, counts its runs, keeps the thread of the last one
		class TestJob : public BackgroundJob
		{
		public:
			explicit TestJob(std::function<void()> body = nullptr)
			: _body(std::move(body))
			{
			}

			~TestJob() override
			{
				++_deletedCount;
			}

			std::function<void()>   _body;
			std::atomic<uint32_t>   _runCount = 0;
			std::atomic<Thread::Id> _thread = Thread::InvalidId;

			static inline std::atomic<uint32_t> _deletedCount = 0;

		protected:
			void Execute() override
			{
				_thread = Thread::GetCurrentThreadId();
				if (_body != nullptr)
				{
					_body();
				}
				++_runCount;
			}
		};

		/// @brief Keeps a thread of the scheduler busy until opened
		class BlockingJob : public TestJob
		{
		public:
			BlockingJob()
			: TestJob(
				  [this]()
				  {
					  _started.Open();
					  _gate.Wait();
				  })
			{
			}

			Gate _started;
			Gate _gate;
		};

		/// @brief Until it is true, false after a while
		template<typename _Condition_>
		bool WaitUntil(_Condition_&& condition)
		{
			const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
			while (condition() == false)
			{
				if (std::chrono::steady_clock::now() > end)
				{
					return false;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
			return true;
		}
	}

	class BackgroundSchedulerTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			TestJob::_deletedCount = 0;
			BackgroundScheduler::CreateInstance();
		}

		void TearDown() override
		{
			BackgroundScheduler::DestroyInstance();
		}

		static BackgroundScheduler& Scheduler()
		{
			return *BackgroundScheduler::GetInstance();
		}

		/// @brief Its only thread busy until the blocker is opened: what is pushed meanwhile stays queued. Before anything else is pushed
		void BlockTheOnlyThread(BlockingJob& blocker)
		{
			Scheduler().SetThreadCount(1);
			Scheduler().Push(blocker, BackgroundJob::Priority::High);
			blocker._started.Wait();
		}

		/// @brief Done, before it goes
		void Unblock(BlockingJob& blocker)
		{
			blocker._gate.Open();
			Scheduler().Wait(blocker);
		}
	};

	// Run by one of its threads, of a low priority, started by the first job
	TEST_F(BackgroundSchedulerTest, RunByItsThreads)
	{
		EXPECT_EQ(Scheduler().GetThreadCount(), BackgroundScheduler::GetDefaultThreadCount());
		EXPECT_LE(BackgroundScheduler::GetDefaultThreadCount(), BackgroundScheduler::DefaultMaxThreadCount);

		TestJob job;
		EXPECT_EQ(job.GetState(), BackgroundJob::State::Idle);
		Scheduler().Push(job, BackgroundJob::Priority::Normal);
		ASSERT_TRUE(WaitUntil([&job]() { return job.GetState() == BackgroundJob::State::Done; }));
		EXPECT_EQ(job._runCount, 1u);
		EXPECT_NE(job._thread.load(), Thread::GetCurrentThreadId());
	}

	// High first, Low last, in each the first one pushed first
	TEST_F(BackgroundSchedulerTest, ByPriority)
	{
		BlockingJob blocker;
		BlockTheOnlyThread(blocker);

		std::mutex  orderMutex;
		Vector<int> order;
		auto        jobOf = [&](int name)
		{
			return [&, name]()
			{
				std::scoped_lock lock(orderMutex);
				order.PushBack(name);
			};
		};
		TestJob low(jobOf(1));
		TestJob normal(jobOf(2));
		TestJob high(jobOf(3));
		TestJob secondLow(jobOf(4));
		TestJob secondHigh(jobOf(5));
		Scheduler().Push(low, BackgroundJob::Priority::Low);
		Scheduler().Push(normal, BackgroundJob::Priority::Normal);
		Scheduler().Push(high, BackgroundJob::Priority::High);
		Scheduler().Push(secondLow, BackgroundJob::Priority::Low);
		Scheduler().Push(secondHigh, BackgroundJob::Priority::High);
		EXPECT_EQ(secondLow.GetPriority(), BackgroundJob::Priority::Low);

		Unblock(blocker);
		ASSERT_TRUE(WaitUntil([&secondLow]() { return secondLow.GetState() == BackgroundJob::State::Done; }));
		ASSERT_EQ(order.Size(), 5u);
		EXPECT_EQ(order[0], 3);
		EXPECT_EQ(order[1], 5);
		EXPECT_EQ(order[2], 2);
		EXPECT_EQ(order[3], 1);
		EXPECT_EQ(order[4], 4);
	}

	// Canceled while queued: never run; running or done, it can't be anymore
	TEST_F(BackgroundSchedulerTest, Canceled)
	{
		BlockingJob blocker;
		BlockTheOnlyThread(blocker);
		EXPECT_FALSE(Scheduler().Cancel(blocker)); // Running

		TestJob job;
		Scheduler().Push(job, BackgroundJob::Priority::Normal);
		EXPECT_TRUE(Scheduler().Cancel(job));
		EXPECT_EQ(job.GetState(), BackgroundJob::State::Canceled);
		EXPECT_FALSE(Scheduler().Cancel(job));
		Scheduler().Wait(job); // Over already

		Unblock(blocker);
		EXPECT_EQ(blocker.GetState(), BackgroundJob::State::Done);
		EXPECT_FALSE(Scheduler().Cancel(blocker));
		EXPECT_EQ(job._runCount, 0u);
	}

	// Waited for while it is queued: run by the thread waiting for it, nothing waits for a busy thread
	TEST_F(BackgroundSchedulerTest, WaitRunsWhatIsQueued)
	{
		BlockingJob blocker;
		BlockTheOnlyThread(blocker);

		TestJob job;
		Scheduler().Wait(job); // Never pushed: nothing to wait for
		EXPECT_EQ(job.GetState(), BackgroundJob::State::Idle);
		Scheduler().Push(job, BackgroundJob::Priority::Low);
		Scheduler().Wait(job);
		EXPECT_EQ(job.GetState(), BackgroundJob::State::Done);
		EXPECT_EQ(job._thread.load(), Thread::GetCurrentThreadId());
		EXPECT_EQ(job._runCount, 1u);
		Scheduler().Wait(job); // Over already
		EXPECT_EQ(job._runCount, 1u);

		Unblock(blocker);
	}

	// Waited for while another thread runs it: until it is done
	TEST_F(BackgroundSchedulerTest, WaitForARunningOne)
	{
		BlockingJob blocker;
		Scheduler().Push(blocker, BackgroundJob::Priority::Normal);
		blocker._started.Wait();
		std::thread opener(
			[&blocker]()
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(50));
				blocker._gate.Open();
			});
		Scheduler().Wait(blocker);
		EXPECT_EQ(blocker.GetState(), BackgroundJob::State::Done);
		EXPECT_EQ(blocker._runCount, 1u);
		opener.join();
	}

	// Pushed again once it is over: canceled or done
	TEST_F(BackgroundSchedulerTest, PushedAgain)
	{
		BlockingJob blocker;
		BlockTheOnlyThread(blocker);
		TestJob job;
		Scheduler().Push(job, BackgroundJob::Priority::Normal);
		EXPECT_TRUE(Scheduler().Cancel(job));
		Scheduler().Push(job, BackgroundJob::Priority::Normal);
		Unblock(blocker);
		ASSERT_TRUE(WaitUntil([&job]() { return job.GetState() == BackgroundJob::State::Done; }));
		Scheduler().Push(job, BackgroundJob::Priority::Low);
		ASSERT_TRUE(WaitUntil([&job]() { return job.GetState() == BackgroundJob::State::Done && job._runCount == 2; }));
		EXPECT_EQ(job._runCount, 2u);
	}

	// Deleted by the scheduler once done or canceled
	TEST_F(BackgroundSchedulerTest, AutoDeleted)
	{
		BlockingJob blocker;
		BlockTheOnlyThread(blocker);
		TestJob* canceled = DefaultAllocator::GetInstance().New<TestJob>();
		canceled->SetAutoDelete(true);
		Scheduler().Push(*canceled, BackgroundJob::Priority::Normal);
		EXPECT_TRUE(Scheduler().Cancel(*canceled));
		EXPECT_EQ(TestJob::_deletedCount, 1u);
		Unblock(blocker);

		TestJob* done = DefaultAllocator::GetInstance().New<TestJob>();
		done->SetAutoDelete(true);
		Scheduler().Push(*done, BackgroundJob::Priority::Normal);
		ASSERT_TRUE(WaitUntil([]() { return TestJob::_deletedCount == 2; }));
	}

	// A job waiting for another, a thread only: run by the first one's thread
	TEST_F(BackgroundSchedulerTest, JobWaitingForAnother)
	{
		Scheduler().SetThreadCount(1);
		TestJob inner;
		TestJob outer(
			[&inner]()
			{
				BackgroundScheduler::GetInstance()->Push(inner, BackgroundJob::Priority::Normal);
				BackgroundScheduler::GetInstance()->Wait(inner);
			});
		Scheduler().Push(outer, BackgroundJob::Priority::Normal);
		ASSERT_TRUE(WaitUntil([&outer]() { return outer.GetState() == BackgroundJob::State::Done; }));
		EXPECT_EQ(inner.GetState(), BackgroundJob::State::Done);
		EXPECT_EQ(inner._thread.load(), outer._thread.load());
	}

	// Destroyed: what is queued canceled (deleted if it is auto deleted), what is running done before the threads stop
	TEST_F(BackgroundSchedulerTest, Destroyed)
	{
		BlockingJob blocker;
		BlockTheOnlyThread(blocker);
		TestJob queued;
		Scheduler().Push(queued, BackgroundJob::Priority::Normal);
		TestJob* autoDeleted = DefaultAllocator::GetInstance().New<TestJob>();
		autoDeleted->SetAutoDelete(true);
		Scheduler().Push(*autoDeleted, BackgroundJob::Priority::Low);

		std::thread opener(
			[&blocker]()
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(50));
				blocker._gate.Open();
			});
		BackgroundScheduler::DestroyInstance();
		opener.join();

		EXPECT_EQ(blocker.GetState(), BackgroundJob::State::Done);
		EXPECT_EQ(queued.GetState(), BackgroundJob::State::Canceled);
		EXPECT_EQ(queued._runCount, 0u);
		EXPECT_EQ(TestJob::_deletedCount, 1u);
		BackgroundScheduler::CreateInstance(); // For TearDown
	}

	// Pushed, waited for, canceled by several threads at once: each run once, none lost
	TEST_F(BackgroundSchedulerTest, BySeveralThreadsAtOnce)
	{
		constexpr uint32_t threadCount = 8;
		constexpr uint32_t jobCount = 200;

		std::atomic<uint32_t>              runCount = 0;
		std::vector<std::vector<TestJob*>> jobs(threadCount);
		std::vector<std::thread>           threads;
		std::atomic<uint32_t>              canceledCount = 0;
		for (uint32_t threadIndex = 0; threadIndex < threadCount; ++threadIndex)
		{
			threads.emplace_back(
				[&, threadIndex]()
				{
					for (uint32_t index = 0; index < jobCount; ++index)
					{
						TestJob* job = DefaultAllocator::GetInstance().New<TestJob>([&runCount]() { ++runCount; });
						jobs[threadIndex].push_back(job);
						Scheduler().Push(*job, static_cast<BackgroundJob::Priority>(index % 3));
						if (index % 7 == 0 && Scheduler().Cancel(*job))
						{
							++canceledCount;
						}
						else if (index % 5 == 0)
						{
							Scheduler().Wait(*job);
						}
					}
					for (TestJob* job : jobs[threadIndex])
					{
						Scheduler().Wait(*job);
					}
				});
		}
		for (std::thread& thread : threads)
		{
			thread.join();
		}

		uint32_t doneCount = 0;
		for (const std::vector<TestJob*>& jobsOfAThread : jobs)
		{
			for (TestJob* job : jobsOfAThread)
			{
				const BackgroundJob::State state = job->GetState();
				EXPECT_TRUE(state == BackgroundJob::State::Done || state == BackgroundJob::State::Canceled);
				EXPECT_EQ(job->_runCount, (state == BackgroundJob::State::Done) ? 1u : 0u);
				doneCount += (state == BackgroundJob::State::Done) ? 1 : 0;
				DefaultAllocator::GetInstance().Delete(job);
			}
		}
		EXPECT_EQ(doneCount + canceledCount, threadCount * jobCount);
		EXPECT_EQ(runCount, doneCount);
	}
}
