#include <gtest/gtest.h>

#include <HodEngine/Editor/TaskTracker/TaskTracker.hpp>

#include <chrono>
#include <cstdint>
#include <thread>

namespace hod
{
	namespace
	{
		uint64_t CreateTask(TaskTracker& taskTracker, const char* name, TaskStatus status)
		{
			uint64_t id = taskTracker.CreateTask(name, "");
			taskTracker.UpdateTaskStatus(id, status);
			return id;
		}

		uint32_t Count(TaskTracker& taskTracker)
		{
			uint32_t count = 0;
			taskTracker.ForEachTasks([&count](const Task&) { ++count; });
			return count;
		}
	}

	// The tasks deleted one by one (the delete button)
	TEST(TaskTracker, RemoveTask)
	{
		TaskTracker taskTracker;
		uint64_t    first = CreateTask(taskTracker, "First", TaskStatus::Failed);
		uint64_t    second = CreateTask(taskTracker, "Second", TaskStatus::Succeeded);

		EXPECT_TRUE(taskTracker.RemoveTask(first));
		EXPECT_EQ(Count(taskTracker), 1u);
		EXPECT_FALSE(taskTracker.RemoveTask(first));

		// What does it may update it still: nothing happens
		EXPECT_FALSE(taskTracker.UpdateTaskStatus(first, TaskStatus::Succeeded));
		EXPECT_FALSE(taskTracker.UpdateTaskDescription(first, "Over"));
		EXPECT_TRUE(taskTracker.UpdateTaskDescription(second, "Over"));
	}

	// 0 is no task: what updates it (a cook without a task) touches none
	TEST(TaskTracker, NoTaskIsZero)
	{
		TaskTracker taskTracker;
		uint64_t    first = CreateTask(taskTracker, "First", TaskStatus::Running);
		EXPECT_NE(first, 0u);
		EXPECT_FALSE(taskTracker.UpdateTaskStatus(0, TaskStatus::Failed));
		EXPECT_EQ(taskTracker.GetSummary()._failedCount, 0u);
	}

	// The bottom bar's: the remaining ones counted, the first running one shown (the first pending one if none runs), the failed ones counted
	TEST(TaskTracker, Summary)
	{
		TaskTracker taskTracker;
		TaskTracker::Summary summary = taskTracker.GetSummary();
		EXPECT_EQ(summary._taskCount, 0u);
		EXPECT_EQ(summary._remainingCount, 0u);
		EXPECT_EQ(summary._failedCount, 0u);
		EXPECT_TRUE(summary._currentName.Empty());

		CreateTask(taskTracker, "Queued", TaskStatus::Pending);
		CreateTask(taskTracker, "Failed", TaskStatus::Failed);
		uint64_t running = CreateTask(taskTracker, "Running", TaskStatus::Running);
		taskTracker.UpdateTaskProgress(running, 0.25f);
		CreateTask(taskTracker, "Succeeded", TaskStatus::Succeeded);
		uint64_t alsoRunning = CreateTask(taskTracker, "Also running", TaskStatus::Running);

		summary = taskTracker.GetSummary();
		EXPECT_EQ(summary._taskCount, 5u); // The finished ones included
		EXPECT_EQ(summary._remainingCount, 3u);
		EXPECT_EQ(summary._failedCount, 1u);
		EXPECT_STREQ(summary._currentName.CStr(), "Running");
		EXPECT_FLOAT_EQ(summary._currentPercent, 0.25f);

		taskTracker.UpdateTaskStatus(running, TaskStatus::Succeeded);
		EXPECT_STREQ(taskTracker.GetSummary()._currentName.CStr(), "Also running");

		taskTracker.RemoveFinishedTasks();
		summary = taskTracker.GetSummary();
		EXPECT_EQ(summary._taskCount, 2u);
		EXPECT_EQ(summary._remainingCount, 2u);
		EXPECT_EQ(summary._failedCount, 0u); // Removed

		// None running: the first pending one
		taskTracker.UpdateTaskStatus(alsoRunning, TaskStatus::Succeeded);
		summary = taskTracker.GetSummary();
		EXPECT_EQ(summary._remainingCount, 1u);
		EXPECT_STREQ(summary._currentName.CStr(), "Queued");
	}

	// None going on, the bottom bar shows the one finished last, until it is removed
	TEST(TaskTracker, LastFinished)
	{
		TaskTracker taskTracker;
		uint64_t    first = CreateTask(taskTracker, "First", TaskStatus::Running);
		uint64_t    second = CreateTask(taskTracker, "Second", TaskStatus::Running);
		EXPECT_TRUE(taskTracker.GetSummary()._lastFinishedName.Empty());

		taskTracker.UpdateTaskStatus(second, TaskStatus::Failed);
		std::this_thread::sleep_for(std::chrono::milliseconds(2)); // Finished after it, whatever their order
		taskTracker.UpdateTaskStatus(first, TaskStatus::Succeeded);
		TaskTracker::Summary summary = taskTracker.GetSummary();
		EXPECT_STREQ(summary._lastFinishedName.CStr(), "First");
		EXPECT_EQ(summary._lastFinishedStatus, TaskStatus::Succeeded);
		EXPECT_GE(summary._lastFinishedSeconds, 0.0);
		EXPECT_LT(summary._lastFinishedSeconds, 60.0);

		// Running again: not finished anymore
		taskTracker.UpdateTaskStatus(first, TaskStatus::Running);
		EXPECT_STREQ(taskTracker.GetSummary()._lastFinishedName.CStr(), "Second");

		taskTracker.RemoveFinishedTasks();
		EXPECT_TRUE(taskTracker.GetSummary()._lastFinishedName.Empty());
	}

	// Clear inactive: the finished ones go, the others stay
	TEST(TaskTracker, RemoveFinishedTasks)
	{
		TaskTracker taskTracker;
		CreateTask(taskTracker, "Succeeded", TaskStatus::Succeeded);
		CreateTask(taskTracker, "Failed", TaskStatus::Failed);
		CreateTask(taskTracker, "Canceled", TaskStatus::Canceled);
		uint64_t pending = CreateTask(taskTracker, "Pending", TaskStatus::Pending);
		uint64_t running = CreateTask(taskTracker, "Running", TaskStatus::Running);

		taskTracker.RemoveFinishedTasks();

		EXPECT_EQ(Count(taskTracker), 2u);
		bool pendingKept = false;
		bool runningKept = false;
		taskTracker.ForEachTasks(
			[&](const Task& task)
			{
				pendingKept |= (task.id == pending);
				runningKept |= (task.id == running);
			});
		EXPECT_TRUE(pendingKept);
		EXPECT_TRUE(runningKept);
	}

	// Its show button: its callback called out of the tracker's lock (it may update the tasks), nothing without one or once removed
	TEST(TaskTracker, ShowTask)
	{
		TaskTracker taskTracker;
		uint32_t    shownCount = 0;
		uint64_t    shown = 0;
		shown = taskTracker.CreateTask("Shown", "", nullptr,
		                               [&]()
		                               {
										   ++shownCount;
										   EXPECT_TRUE(taskTracker.UpdateTaskDescription(shown, "Shown")); // Would lock again under the lock
									   });
		uint64_t plain = CreateTask(taskTracker, "Plain", TaskStatus::Running);

		EXPECT_TRUE(taskTracker.ShowTask(shown));
		EXPECT_EQ(shownCount, 1u);
		EXPECT_FALSE(taskTracker.ShowTask(plain));
		EXPECT_FALSE(taskTracker.ShowTask(0));

		taskTracker.RemoveTask(shown);
		EXPECT_FALSE(taskTracker.ShowTask(shown));
		EXPECT_EQ(shownCount, 1u);
	}
}
