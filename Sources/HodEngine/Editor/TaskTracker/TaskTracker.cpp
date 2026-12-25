#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/TaskTracker/TaskTracker.hpp"

#include <HodEngine/Core/Math.hpp>
#include <HodEngine/Core/Time/SystemTime.hpp>

namespace hod::inline editor
{
	/// @brief The tasks left (what did them is over)
	TaskTracker::~TaskTracker()
	{
		for (Task* task : _tasks)
		{
			DefaultAllocator::GetInstance().Delete(task);
		}
	}

	Task* TaskTracker::FindTask(uint64_t id) const
	{
		for (uint32_t i = 0; i < _tasks.Size(); ++i)
		{
			if (_tasks[i]->id == id)
			{
				return _tasks[i];
			}
		}
		return nullptr;
	}

	uint64_t TaskTracker::CreateTask(std::string_view name, std::string_view description, const std::function<bool()>& cancelCallback,
	                                 const std::function<void()>& showCallback)
	{
		uint64_t id = _nextTaskId.fetch_add(1);

		Task* task = DefaultAllocator::GetInstance().New<Task>();
		task->id = id;
		task->name = name;
		task->description = description;
		task->status = TaskStatus::Pending;
		task->cancelCallback = cancelCallback;
		task->showCallback = showCallback;

		std::scoped_lock lock(_taskLock);
		_tasks.PushBack(task);

		return id;
	}

	bool TaskTracker::UpdateTaskName(uint64_t id, std::string_view name)
	{
		std::scoped_lock lock(_taskLock);
		Task* task = FindTask(id);
		if (task == nullptr)
		{
			return false;
		}
		task->name = name;
		return true;
	}

	bool TaskTracker::UpdateTaskDescription(uint64_t id, std::string_view description)
	{
		std::scoped_lock lock(_taskLock);
		Task* task = FindTask(id);
		if (task == nullptr)
		{
			return false;
		}
		task->description = description;
		return true;
	}

	bool TaskTracker::UpdateTaskProgress(uint64_t id, float percent, float remainingTime)
	{
		std::scoped_lock lock(_taskLock);
		Task* task = FindTask(id);
		if (task == nullptr)
		{
			return false;
		}
		task->percent = percent;
		task->remainingTime = remainingTime;
		return true;
	}

	bool TaskTracker::UpdateTaskStatus(uint64_t id, TaskStatus status)
	{
		std::scoped_lock lock(_taskLock);
		Task* task = FindTask(id);
		if (task == nullptr)
		{
			return false;
		}
		const bool wasFinished = task->IsFinished();
		task->status = status;
		if (task->IsFinished() == false)
		{
			task->finishedTime = -1.0;
		}
		else if (wasFinished == false)
		{
			task->finishedTime = SystemTime::ToSeconds(SystemTime::Now());
		}
		return true;
	}

	bool TaskTracker::RemoveTask(uint64_t id)
	{
		std::scoped_lock lock(_taskLock);
		for (uint32_t i = 0; i < _tasks.Size(); ++i)
		{
			if (_tasks[i]->id == id)
			{
				DefaultAllocator::GetInstance().Delete(_tasks[i]);
				_tasks.Erase(i);
				return true;
			}
		}
		return false;
	}

	TaskTracker::Summary TaskTracker::GetSummary() const
	{
		Summary     summary;
		const Task* current = nullptr;
		const Task* lastFinished = nullptr;

		std::scoped_lock lock(_taskLock);
		summary._taskCount = _tasks.Size();
		for (const Task* task : _tasks)
		{
			if (task->status == TaskStatus::Failed)
			{
				++summary._failedCount;
			}
			if (task->IsFinished())
			{
				if (lastFinished == nullptr || task->finishedTime > lastFinished->finishedTime)
				{
					lastFinished = task;
				}
				continue;
			}
			++summary._remainingCount;
			if (current == nullptr || (current->status != TaskStatus::Running && task->status == TaskStatus::Running))
			{
				current = task;
			}
		}
		if (current != nullptr)
		{
			summary._currentName = current->name;
			summary._currentPercent = current->percent;
		}
		if (lastFinished != nullptr)
		{
			summary._lastFinishedName = lastFinished->name;
			summary._lastFinishedStatus = lastFinished->status;
			summary._lastFinishedSeconds = Max(SystemTime::ToSeconds(SystemTime::Now()) - lastFinished->finishedTime, 0.0);
		}
		return summary;
	}

	void TaskTracker::RemoveFinishedTasks()
	{
		std::scoped_lock lock(_taskLock);
		uint32_t index = 0;
		while (index < _tasks.Size())
		{
			if (_tasks[index]->IsFinished())
			{
				DefaultAllocator::GetInstance().Delete(_tasks[index]);
				_tasks.Erase(index);
			}
			else
			{
				++index;
			}
		}
	}

	bool TaskTracker::ShowTask(uint64_t id)
	{
		std::function<void()> showCallback;
		{
			std::scoped_lock lock(_taskLock);
			Task* task = FindTask(id);
			if (task == nullptr || task->showCallback == nullptr)
			{
				return false;
			}
			showCallback = task->showCallback;
		}
		showCallback();
		return true;
	}
}
