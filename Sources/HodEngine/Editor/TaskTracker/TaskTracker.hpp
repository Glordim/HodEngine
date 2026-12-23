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
		TaskTracker() = default;
		~TaskTracker();

	public:
		[[nodiscard]] uint64_t CreateTask(std::string_view name, std::string_view description, const std::function<bool()>& cancelCallback = nullptr);

		bool	UpdateTaskName(uint64_t id, std::string_view name);
		bool	UpdateTaskDescription(uint64_t id, std::string_view description);
		bool	UpdateTaskProgress(uint64_t id, float percent, float remainingTime = -1.0f);
		bool	UpdateTaskStatus(uint64_t id, TaskStatus status);

		/// @brief What does it may still update it: done by its id, nothing once it is removed
		bool	RemoveTask(uint64_t id);
		/// @brief The finished ones (see Task::IsFinished)
		void	RemoveFinishedTasks();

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
		std::atomic<uint64_t>	_nextTaskId = { 0 };

		std::mutex				_taskLock;
		Vector<Task*>			_tasks;
	};
}
