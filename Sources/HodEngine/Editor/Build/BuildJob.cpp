#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Build/BuildJob.hpp"

#include "HodEngine/Editor/TaskTracker/TaskTracker.hpp"

#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>
#include <HodEngine/ImGui/DearImGui/imgui.h>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

#include <fmt/format.h>

#include <cassert>
#include <mutex>
#include <utility>

namespace hod::inline editor
{
	/// @brief
	BuildJob::~BuildJob()
	{
		BackgroundScheduler* scheduler = BackgroundScheduler::GetInstance();
		if (scheduler != nullptr && scheduler->Cancel(*this) == false)
		{
			scheduler->Wait(*this); // It may still be returning, the build over
		}
	}

	/// @brief
	/// @param taskTracker
	/// @param task
	void BuildJob::Start(TaskTracker* taskTracker, uint64_t task)
	{
		BackgroundScheduler::GetInstance()->Wait(*this);
		for (std::atomic<StepStatus>& stepStatus : _stepStatuses)
		{
			stepStatus = StepStatus::Pending;
		}
		{
			std::scoped_lock lock(_output.GetLock()); // Drawn meanwhile (see DrawOutput)
			_output.Clear();
		}
		_taskTracker = taskTracker;
		_task = task;
		if (_taskTracker != nullptr)
		{
			_taskTracker->UpdateTaskStatus(_task, TaskStatus::Running);
			_taskTracker->UpdateTaskProgress(_task, -1.0f); // Not known: its steps don't last alike
		}

		bool started = false;
		{
			ScopedEnableOutputBucket scopedEnableOutputBucket(_output); // What they print, as its thread's
			started = RunMainThreadSteps();
		}
		if (started == false)
		{
			Finish();
			return;
		}
		BackgroundScheduler::GetInstance()->Push(*this, BackgroundJob::Priority::Normal);
	}

	/// @brief
	/// @return
	bool BuildJob::IsBuilding() const
	{
		const State state = GetState();
		return state == State::Queued || state == State::Running;
	}

	/// @brief
	/// @return
	bool BuildJob::HasFailed() const
	{
		for (uint32_t step = 0; step < _stepNames.Size(); ++step)
		{
			if (_stepStatuses[step] == StepStatus::Failed)
			{
				return true;
			}
		}
		return false;
	}

	/// @brief
	/// @return
	bool BuildJob::HasSucceeded() const
	{
		for (uint32_t step = 0; step < _stepNames.Size(); ++step)
		{
			if (_stepStatuses[step] != StepStatus::Succeeded)
			{
				return false;
			}
		}
		return _stepNames.Empty() == false;
	}

	/// @brief
	/// @return
	uint32_t BuildJob::GetStepCount() const
	{
		return _stepNames.Size();
	}

	/// @brief
	/// @param step
	/// @return
	const char* BuildJob::GetStepName(uint32_t step) const
	{
		return _stepNames[step];
	}

	/// @brief
	/// @param step
	/// @return
	BuildJob::StepStatus BuildJob::GetStepStatus(uint32_t step) const
	{
		return _stepStatuses[step];
	}

	/// @brief
	/// @return
	const OutputBucket& BuildJob::GetOutput() const
	{
		return _output;
	}

	/// @brief
	/// @param name
	/// @return
	uint32_t BuildJob::AddStep(const char* name)
	{
		assert(_stepNames.Size() < MaxStepCount);
		_stepNames.PushBack(name);
		return _stepNames.Size() - 1;
	}

	/// @brief
	/// @return
	bool BuildJob::RunMainThreadSteps()
	{
		return true;
	}

	/// @brief
	void BuildJob::Execute()
	{
		ScopedEnableOutputBucket scopedEnableOutputBucket(_output); // What this thread prints: CMake's output
		ExecuteSteps();
		Finish();
	}

	/// @brief
	/// @param step
	void BuildJob::BeginStep(uint32_t step)
	{
		_stepStatuses[step] = StepStatus::Running;
		if (_taskTracker != nullptr)
		{
			_taskTracker->UpdateTaskDescription(_task, fmt::format("{} ({}/{})", _stepNames[step], step + 1, _stepNames.Size()));
		}
	}

	/// @brief
	/// @param step
	/// @param succeeded
	void BuildJob::EndStep(uint32_t step, bool succeeded)
	{
		_stepStatuses[step] = succeeded ? StepStatus::Succeeded : StepStatus::Failed;
	}

	/// @brief
	void BuildJob::Finish()
	{
		if (_taskTracker != nullptr)
		{
			_taskTracker->UpdateTaskStatus(_task, HasSucceeded() ? TaskStatus::Succeeded : TaskStatus::Failed);
		}
	}

	/// @brief
	void BuildJob::DrawSteps() const
	{
		static const ImVec4 stepStatusToColor[std::to_underlying(StepStatus::Count)] = {
			ImVec4(0.7f, 0.7f, 0.7f, 1.0f),
			ImVec4(1.0f, 1.0f, 1.0f, 1.0f),
			ImVec4(0.0f, 1.0f, 0.0f, 1.0f),
			ImVec4(1.0f, 0.0f, 0.0f, 1.0f),
		};

		static const char* stepStatusToIcon[std::to_underlying(StepStatus::Count)] = {
			ICON_MDI_CIRCLE_OUTLINE,
			ICON_MDI_DOTS_HORIZONTAL_CIRCLE,
			ICON_MDI_CHECK_CIRCLE,
			ICON_MDI_CLOSE_CIRCLE,
		};

		for (uint32_t step = 0; step < _stepNames.Size(); ++step)
		{
			const StepStatus stepStatus = _stepStatuses[step];
			ImGui::TextColored(stepStatusToColor[std::to_underlying(stepStatus)], "%s", stepStatusToIcon[std::to_underlying(stepStatus)]);
			ImGui::SameLine();
			ImGui::TextUnformatted(_stepNames[step]);
		}
	}

	/// @brief
	void BuildJob::DrawOutput() const
	{
		ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_BorderShadow, ImVec4(0, 0, 0, 0));

		String fullLog;
		fullLog.Reserve(4096);
		_output.GetLock().lock();
		for (const Output& output : _output.GetOutputs())
		{
			fullLog.Append(output.GetContent());
			fullLog.Append("\n");
		}
		_output.GetLock().unlock();

		ImGui::InputTextMultiline("##Log", fullLog.Data(), fullLog.Capacity() + 1, ImVec2(-1, -1), ImGuiInputTextFlags_ReadOnly | ImGuiInputTextFlags_WordWrap);
		ImGui::PopStyleColor(3);
	}
}
