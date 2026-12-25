#include <gtest/gtest.h>

#include <HodEngine/Core/Output/OutputBucket.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Editor/Build/BuildJob.hpp>
#include <HodEngine/Editor/TaskTracker/TaskTracker.hpp>
#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string_view>
#include <thread>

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

		/// @brief Its steps succeed or fail as told, its first one on the main thread (see RunMainThreadSteps), each one printing its name
		class TestBuild : public BuildJob
		{
		public:
			TestBuild()
			{
				_checkStep = AddStep("Check");
				_firstStep = AddStep("First");
				_secondStep = AddStep("Second");
			}

			bool  _checkSucceeds = true;
			bool  _firstSucceeds = true;
			bool  _secondSucceeds = true;
			Gate* _firstGate = nullptr; // Not null: the first step waits for it, once started (see _firstStarted)
			Gate  _firstStarted;

			std::thread::id _checkThread;
			std::thread::id _firstThread;

			uint32_t _checkStep = 0;
			uint32_t _firstStep = 0;
			uint32_t _secondStep = 0;

		protected:
			bool RunMainThreadSteps() override
			{
				return RunStep(_checkStep,
				               [this]()
				               {
								   _checkThread = std::this_thread::get_id();
								   OUTPUT_MESSAGE("Check runs");
								   return _checkSucceeds;
							   });
			}

			void ExecuteSteps() override
			{
				const bool firstSucceeded = RunStep(_firstStep,
				                                    [this]()
				                                    {
														_firstThread = std::this_thread::get_id();
														OUTPUT_MESSAGE("First runs");
														_firstStarted.Open();
														if (_firstGate != nullptr)
														{
															_firstGate->Wait();
														}
														return _firstSucceeds;
													});
				if (firstSucceeded)
				{
					RunStep(_secondStep,
					        [this]()
					        {
								OUTPUT_MESSAGE("Second runs");
								return _secondSucceeds;
							});
				}
			}
		};

		/// @brief A scheduler of its own: its threads run the builds
		class BuildJobTest : public ::testing::Test
		{
		protected:
			void SetUp() override
			{
				BackgroundScheduler::CreateInstance();
			}

			void TearDown() override
			{
				BackgroundScheduler::DestroyInstance();
			}

			static void WaitFor(BuildJob& build)
			{
				BackgroundScheduler::GetInstance()->Wait(build);
			}
		};

		/// @brief What its steps printed, a line each
		String GetOutput(const BuildJob& build)
		{
			String           output;
			std::scoped_lock lock(build.GetOutput().GetLock());
			for (const Output& line : build.GetOutput().GetOutputs())
			{
				output += line.GetContent();
				output += "\n";
			}
			return output;
		}

		bool Contains(const String& text, std::string_view part)
		{
			return std::string_view(text.CStr(), text.Length()).find(part) != std::string_view::npos;
		}

		Task FindTask(TaskTracker& taskTracker, uint64_t id)
		{
			Task found;
			taskTracker.ForEachTasks(
				[&found, id](const Task& task)
				{
					if (task.id == id)
					{
						found = task;
					}
				});
			return found;
		}
	}

	// Its steps in order, the first one on the main thread, the others on a thread of the scheduler; what they print kept; its task following it
	TEST_F(BuildJobTest, Succeeded)
	{
		TaskTracker taskTracker;
		uint64_t    task = taskTracker.CreateTask("Build", "");
		Gate        firstGate;
		TestBuild   build;
		build._firstGate = &firstGate;
		EXPECT_EQ(build.GetStepCount(), 3u);
		EXPECT_STREQ(build.GetStepName(1), "First");

		build.Start(&taskTracker, task);
		EXPECT_EQ(build._checkThread, std::this_thread::get_id());
		EXPECT_EQ(build.GetStepStatus(build._checkStep), BuildJob::StepStatus::Succeeded);

		// Meanwhile: building, its task running at its step
		build._firstStarted.Wait();
		EXPECT_TRUE(build.IsBuilding());
		EXPECT_FALSE(build.HasSucceeded());
		EXPECT_FALSE(build.HasFailed());
		EXPECT_EQ(build.GetStepStatus(build._firstStep), BuildJob::StepStatus::Running);
		EXPECT_EQ(build.GetStepStatus(build._secondStep), BuildJob::StepStatus::Pending);
		Task running = FindTask(taskTracker, task);
		EXPECT_EQ(running.status, TaskStatus::Running);
		EXPECT_STREQ(running.description.CStr(), "First (2/3)");

		firstGate.Open();
		WaitFor(build);
		EXPECT_NE(build._firstThread, std::this_thread::get_id());
		EXPECT_FALSE(build.IsBuilding());
		EXPECT_TRUE(build.HasSucceeded());
		EXPECT_FALSE(build.HasFailed());
		EXPECT_EQ(build.GetStepStatus(build._secondStep), BuildJob::StepStatus::Succeeded);
		EXPECT_EQ(FindTask(taskTracker, task).status, TaskStatus::Succeeded);

		const String output = GetOutput(build);
		EXPECT_TRUE(Contains(output, "Check runs")); // Printed by the main thread
		EXPECT_TRUE(Contains(output, "First runs"));
		EXPECT_TRUE(Contains(output, "Second runs"));
	}

	// It stops at the step that fails, its task failed
	TEST_F(BuildJobTest, StopsAtTheFailedStep)
	{
		TaskTracker taskTracker;
		uint64_t    task = taskTracker.CreateTask("Build", "");
		TestBuild   build;
		build._firstSucceeds = false;

		build.Start(&taskTracker, task);
		WaitFor(build);
		EXPECT_TRUE(build.HasFailed());
		EXPECT_FALSE(build.HasSucceeded());
		EXPECT_EQ(build.GetStepStatus(build._firstStep), BuildJob::StepStatus::Failed);
		EXPECT_EQ(build.GetStepStatus(build._secondStep), BuildJob::StepStatus::Pending);
		EXPECT_FALSE(Contains(GetOutput(build), "Second runs"));
		EXPECT_EQ(FindTask(taskTracker, task).status, TaskStatus::Failed);
	}

	// A step of the main thread failing: never pushed, failed at once, what it printed kept
	TEST_F(BuildJobTest, MainThreadStepFailed)
	{
		TaskTracker taskTracker;
		uint64_t    task = taskTracker.CreateTask("Build", "");
		TestBuild   build;
		build._checkSucceeds = false;

		build.Start(&taskTracker, task);
		EXPECT_EQ(build.GetState(), BackgroundJob::State::Idle);
		EXPECT_FALSE(build.IsBuilding());
		EXPECT_TRUE(build.HasFailed());
		EXPECT_EQ(build.GetStepStatus(build._firstStep), BuildJob::StepStatus::Pending);
		EXPECT_TRUE(Contains(GetOutput(build), "Check runs"));
		EXPECT_EQ(FindTask(taskTracker, task).status, TaskStatus::Failed);
	}

	// Started again: its steps pending again, its output cleared; without a task
	TEST_F(BuildJobTest, StartedAgain)
	{
		TestBuild build;
		build._secondSucceeds = false;
		build.Start();
		WaitFor(build);
		EXPECT_TRUE(build.HasFailed());

		build._secondSucceeds = true;
		build._checkSucceeds = false;
		build.Start();
		EXPECT_TRUE(build.HasFailed());
		EXPECT_EQ(build.GetStepStatus(build._firstStep), BuildJob::StepStatus::Pending);
		EXPECT_EQ(build.GetStepStatus(build._secondStep), BuildJob::StepStatus::Pending);
		EXPECT_FALSE(Contains(GetOutput(build), "First runs"));

		build._checkSucceeds = true;
		build.Start();
		WaitFor(build);
		EXPECT_TRUE(build.HasSucceeded());
		EXPECT_FALSE(build.HasFailed());
	}
}
