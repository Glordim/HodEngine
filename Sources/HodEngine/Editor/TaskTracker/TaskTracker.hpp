#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string_view>

namespace hod::inline editor
{
	enum class TaskStatus
	{
		Pending,
		Running,
		Succeeded,
		Failed,
		Canceled,
	};

	struct Task
	{
		uint64_t id;
		String name;
		String description;
		float startTime = -1.0f;
		float remainingTime = -1.0f;
		float percent = -1.0f;
		TaskStatus status = TaskStatus::Pending;
		std::function<bool()> cancelCallback;
		std::function<void()> showCallback; // What shows it in full (its window, see TaskTracker::ShowTask): its button in the panel
		double finishedTime = -1.0; // When it finished (SystemTime::ToSeconds), -1 before

		/// @brief Succeeded, failed or canceled: what does it is over
		bool IsFinished() const
		{
			return status == TaskStatus::Succeeded || status == TaskStatus::Failed || status == TaskStatus::Canceled;
		}
	};

	/// @brief
	class HOD_EDITOR_API TaskTracker
	{
	public:
		/// @brief What the editor's bottom bar shows of them (see GetSummary)
		struct Summary
		{
			uint32_t _taskCount = 0;      // All of them, the finished ones included
			uint32_t _remainingCount = 0; // Pending or running
			uint32_t _failedCount = 0;
			String   _currentName;        // The first running one, the first pending one if none runs; empty without
			float    _currentPercent = -1.0f;

			String     _lastFinishedName; // The one finished last, empty without
			TaskStatus _lastFinishedStatus = TaskStatus::Succeeded;
			double     _lastFinishedSeconds = 0.0; // Since it finished
		};

	public:
		TaskTracker() = default;
		~TaskTracker();

	public:
		/// @return Its id, never 0: 0 is no task (what updates it does nothing)
		[[nodiscard]] uint64_t CreateTask(std::string_view name, std::string_view description, const std::function<bool()>& cancelCallback = nullptr,
		                                  const std::function<void()>& showCallback = nullptr);

		bool	UpdateTaskName(uint64_t id, std::string_view name);
		bool	UpdateTaskDescription(uint64_t id, std::string_view description);
		bool	UpdateTaskProgress(uint64_t id, float percent, float remainingTime = -1.0f);
		bool	UpdateTaskStatus(uint64_t id, TaskStatus status);

		/// @brief What does it may still update it: done by its id, nothing once it is removed
		bool	RemoveTask(uint64_t id);
		/// @brief The finished ones (see Task::IsFinished)
		void	RemoveFinishedTasks();

		/// @brief Its showCallback, called out of the tracker's lock: it may update the tasks
		/// @return false without one, or once it is removed
		bool	ShowTask(uint64_t id);

		Summary GetSummary() const;

		template<typename Func>
		void ForEachTasks(Func&& func)
		{
			std::scoped_lock lock(_taskLock);
			for (uint32_t i = 0; i < _tasks.Size(); ++i)
			{
				func(*_tasks[i]);
			}
		}

	private:
		[[nodiscard]] Task* FindTask(uint64_t id) const;

	private:
		std::atomic<uint64_t>	_nextTaskId = { 1 }; // 0 is no task

		mutable std::mutex		_taskLock;
		Vector<Task*>			_tasks;
	};
}
