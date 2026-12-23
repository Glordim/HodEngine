#include <gtest/gtest.h>

#include <HodEngine/Editor/TaskTracker/TaskTracker.hpp>

#include <cstdint>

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
}
