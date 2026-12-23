#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/ProjectModulesBuild.hpp"

#include "HodEngine/Editor/Project.hpp"

#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>
#include <HodEngine/ImGui/DearImGui/imgui.h>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

#include <mutex>
#include <utility>

namespace hod::inline editor
{
	/// @brief
	ProjectModulesBuild::~ProjectModulesBuild()
	{
		BackgroundScheduler* scheduler = BackgroundScheduler::GetInstance();
		if (scheduler != nullptr && scheduler->Cancel(*this) == false)
		{
			scheduler->Wait(*this); // It may still be returning, the build over
		}
	}

	/// @brief
	void ProjectModulesBuild::Start()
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
		BackgroundScheduler::GetInstance()->Push(*this, BackgroundJob::Priority::Normal);
	}

	/// @brief
	/// @param step
	/// @return
	ProjectModulesBuild::StepStatus ProjectModulesBuild::GetStepStatus(Step step) const
	{
		return _stepStatuses[std::to_underlying(step)];
	}

	/// @brief
	/// @return
	bool ProjectModulesBuild::HasFailed() const
	{
		for (const std::atomic<StepStatus>& stepStatus : _stepStatuses)
		{
			if (stepStatus == StepStatus::Failed)
			{
				return true;
			}
		}
		return false;
	}

	/// @brief
	/// @return
	bool ProjectModulesBuild::HasSucceeded() const
	{
		return GetStepStatus(Step::Build) == StepStatus::Succeeded;
	}

	/// @brief
	void ProjectModulesBuild::Execute()
	{
		ScopedEnableOutputBucket scopedEnableOutputBucket(_output); // What this thread prints: CMake's output

		auto run = [this](Step step, auto&& function)
		{
			_stepStatuses[std::to_underlying(step)] = StepStatus::Running;
			const bool succeeded = function();
			_stepStatuses[std::to_underlying(step)] = succeeded ? StepStatus::Succeeded : StepStatus::Failed;
			return succeeded;
		};

		const Project& project = *Project::GetInstance();
		if (run(Step::Prepare, [&project]() { return project.GenerateProjectCMakeLists(); }) && run(Step::Configure, [&project]() { return project.ConfigureProjectModules(); }))
		{
			run(Step::Build, [&project]() { return project.BuildProjectModules(); });
		}
	}

	/// @brief
	void ProjectModulesBuild::DrawSteps() const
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

		static const char* stepNames[std::to_underlying(Step::Count)] = {
			"Prepare",
			"Configure",
			"Build",
		};

		for (uint32_t step = 0; step < std::to_underlying(Step::Count); ++step)
		{
			const StepStatus stepStatus = _stepStatuses[step];
			ImGui::TextColored(stepStatusToColor[std::to_underlying(stepStatus)], "%s", stepStatusToIcon[std::to_underlying(stepStatus)]);
			ImGui::SameLine();
			ImGui::TextUnformatted(stepNames[step]);
		}
	}

	/// @brief
	void ProjectModulesBuild::DrawOutput() const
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
