#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/TaskTracker/TaskTrackerWindow.hpp"
#include "HodEngine/Editor/TaskTracker/TaskTracker.hpp"
#include "HodEngine/Editor/Editor.hpp"

#include "HodEngine/ImGui/DearImGui/imgui.h"
#include "HodEngine/ImGui/Font/IconsMaterialDesignIcons.h"
#include "HodEngine/ImGui/Helper.hpp"
#include <HodEngine/Core/Math.hpp>
#include <HodEngine/ImGui/DearImGui/imgui_internal.h>
#include <cstdint>
#include <cstdio>

namespace hod::inline editor
{
	DESCRIBE_REFLECTED_CLASS(TaskTrackerWindow) {}

	/// @brief
	TaskTrackerWindow::TaskTrackerWindow()
	{
		SetFlags(ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize);
		/*
		uint64_t taskId = 0;
		TaskTracker& taskTracker = Editor::GetInstance()->GetTaskTracker();

		taskId = taskTracker.CreateTask("Basic task", "Basic description");
		taskTracker.UpdateTaskProgress(taskId, 0.02f);

		taskId = taskTracker.CreateTask("Cooking", "Description blabla");
		taskTracker.UpdateTaskProgress(taskId, 0.25f, 43.0f);

		taskId = taskTracker.CreateTask("Import", "");
		taskTracker.UpdateTaskProgress(taskId, 0.42f);

		taskId = taskTracker.CreateTask("Task finished", "Description toto");
		taskTracker.UpdateTaskProgress(taskId, 1.0f);
		taskTracker.UpdateTaskStatus(taskId, TaskStatus::Succeeded);

		taskId = taskTracker.CreateTask("Task finished", "Description toto");
		taskTracker.UpdateTaskProgress(taskId, 0.7f);
		taskTracker.UpdateTaskStatus(taskId, TaskStatus::Failed);

		taskId = taskTracker.CreateTask("Infinite", "Description");
		taskTracker.UpdateTaskProgress(taskId, -1.0f);

		taskId = taskTracker.CreateTask("Cancelable", "Description", [](){ return false; });
		taskTracker.UpdateTaskProgress(taskId, -1.0f);

		taskId = taskTracker.CreateTask("Canceled", "Description toto");
		taskTracker.UpdateTaskProgress(taskId, 0.2f);
		taskTracker.UpdateTaskStatus(taskId, TaskStatus::Canceled);
		*/
	}

	/// @brief
	/// @return
	bool TaskTrackerWindow::Draw()
	{
		ResetHoverAndFocus();
		PushDockTabStyle();
		bool visible = ImGui::Begin(GetIdentifier(), nullptr, GetFlags());
		PopDockTabStyle();
		TrackHoverAndFocus();
		if (visible)
		{
			DrawDockTabContextMenu();
			ExtendClipRectToWindowLeftEdge();
			DrawContent();
		}
		ImGui::End();
		return true;
	}

	/// @brief
	void TaskTrackerWindow::DrawContent()
	{
		TaskTracker& taskTracker = Editor::GetInstance()->GetTaskTracker();

		if (ImGui::Button("Clear inactive"))
		{
			taskTracker.RemoveFinishedTasks();
		}
		ImGui::SeparatorEx(ImGuiSeparatorFlags_Horizontal, 1.0f);

		// Removed once drawn: they are drawn under the tracker's lock (see TaskTracker::ForEachTasks)
		Vector<uint64_t> deletedTasks;
		if (ImGui::BeginChild("Tasks", ImVec2(0.0f, 0.0f), 0, ImGuiWindowFlags_NoBackground))
		{
			taskTracker.ForEachTasks(
				[&](const Task& task)
				{
					if (DrawTask(task))
					{
						deletedTasks.PushBack(task.id);
					}
				});
		}
		ImGui::EndChild();
		for (uint64_t id : deletedTasks)
		{
			taskTracker.RemoveTask(id);
		}
	}

	namespace
	{
		constexpr float SummarySpacing = 8.0f;
		constexpr float SummaryIconSpacing = 4.0f;
		constexpr float SummaryBarWidth = 80.0f;

		/// @brief The width of text, at least the one of reserved: its digits change without moving what is next to it
		float ReservedWidth(const char* text, const char* reserved)
		{
			return Max(ImGui::CalcTextSize(text).x, ImGui::CalcTextSize(reserved).x);
		}

		/// @brief Since when a task finished: "just now", "12 min ago", "3 h ago". As wide as "59 min ago" at most
		void FormatAgo(double seconds, char* buffer, size_t size)
		{
			if (seconds < 60.0)
			{
				std::snprintf(buffer, size, "just now");
			}
			else if (seconds < 3600.0)
			{
				std::snprintf(buffer, size, "%u min ago", static_cast<uint32_t>(seconds / 60.0));
			}
			else
			{
				std::snprintf(buffer, size, "%u h ago", static_cast<uint32_t>(seconds / 3600.0));
			}
		}

		/// @brief A finished task's, as the panel shows it (see DrawTask)
		const char* GetStatusIcon(TaskStatus status, ImU32& color)
		{
			switch (status)
			{
				case TaskStatus::Succeeded:
					color = IM_COL32(0, 255, 0, 255);
					return ICON_MDI_CHECK;
				case TaskStatus::Failed:
					color = IM_COL32(255, 0, 0, 255);
					return ICON_MDI_CLOSE;
				default:
					color = IM_COL32(255, 200, 10, 255);
					return ICON_MDI_CANCEL;
			}
		}

		const char* GetStatusName(TaskStatus status)
		{
			switch (status)
			{
				case TaskStatus::Succeeded:
					return "succeeded";
				case TaskStatus::Failed:
					return "failed";
				default:
					return "canceled";
			}
		}

		constexpr const char* FailedFormat = ICON_MDI_CLOSE_CIRCLE " %u";
		constexpr const char* FailedReserved = ICON_MDI_CLOSE_CIRCLE " 00";
		constexpr const char* RemainingFormat = ICON_MDI_TIMER_SAND " %u";
		constexpr const char* RemainingReserved = ICON_MDI_TIMER_SAND " 00";
		constexpr const char* AgoReserved = "59 min ago";
		constexpr const char* Idle = ICON_MDI_CIRCLE_OFF_OUTLINE " Tasks";
	}

	/// @brief
	/// @param maxWidth
	/// @return
	float TaskTrackerWindow::LayoutSummaryButton(float maxWidth)
	{
		_summary = Editor::GetInstance()->GetTaskTracker().GetSummary();

		const float padding = ImGui::GetStyle().FramePadding.x;
		char        text[64];

		float failedWidth = 0.0f;
		if (_summary._failedCount > 0)
		{
			std::snprintf(text, sizeof(text), FailedFormat, _summary._failedCount);
			failedWidth = SummarySpacing + ReservedWidth(text, FailedReserved);
		}

		if (_summary._remainingCount > 0)
		{
			std::snprintf(text, sizeof(text), RemainingFormat, _summary._remainingCount);
			const float contentWidth = ReservedWidth(text, RemainingReserved) + SummarySpacing + ImGui::CalcTextSize(_summary._currentName.CStr()).x + SummarySpacing + SummaryBarWidth;
			_busyWidth = Max(_busyWidth, padding + contentWidth + failedWidth + padding);
			_summaryWidth = Min(_busyWidth, maxWidth);
			return _summaryWidth;
		}

		_busyWidth = 0.0f;
		float contentWidth = 0.0f;
		if (_summary._lastFinishedName.Empty() == false)
		{
			ImU32 statusColor;
			FormatAgo(_summary._lastFinishedSeconds, text, sizeof(text));
			contentWidth = ImGui::CalcTextSize(GetStatusIcon(_summary._lastFinishedStatus, statusColor)).x + SummaryIconSpacing +
			               ImGui::CalcTextSize(_summary._lastFinishedName.CStr()).x + SummarySpacing + ReservedWidth(text, AgoReserved);
		}
		else
		{
			contentWidth = ImGui::CalcTextSize(Idle).x;
		}
		_summaryWidth = Min(padding + contentWidth + failedWidth + padding, maxWidth);
		return _summaryWidth;
	}

	/// @brief
	/// @param height
	/// @return
	bool TaskTrackerWindow::DrawSummaryButton(float height)
	{
		const float  width = _summaryWidth;
		const ImVec2 min = ImGui::GetCursorScreenPos();
		const ImVec2 max(min.x + width, min.y + height);
		// Without any task, nothing to open (see Editor::CloseFloatingWindows): its place only, no hover, no click
		bool clicked = false;
		if (_summary._taskCount == 0)
		{
			ImGui::Dummy(ImVec2(width, height));
		}
		else
		{
			clicked = ImGui::Button("##Tasks", ImVec2(width, height));
		}
		const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip);

		// Drawn over it, not as widgets: nothing laid out after it. From its right, the most stable first, its text going left
		ImDrawList*       drawList = ImGui::GetWindowDrawList();
		const ImGuiStyle& style = ImGui::GetStyle();
		const ImU32       textColor = ImGui::GetColorU32(ImGuiCol_Text);
		const ImU32       disabledColor = ImGui::GetColorU32(ImGuiCol_TextDisabled);
		const float       textY = min.y + (height - ImGui::GetFontSize()) * 0.5f;
		float             left = min.x + style.FramePadding.x;
		float             right = max.x - style.FramePadding.x;
		char              text[64];

		// The failed ones, until they are removed (see DrawContent)
		if (_summary._failedCount > 0)
		{
			std::snprintf(text, sizeof(text), FailedFormat, _summary._failedCount);
			drawList->AddText(ImVec2(right - ImGui::CalcTextSize(text).x, textY), IM_COL32(255, 80, 80, 255), text);
			right -= ReservedWidth(text, FailedReserved) + SummarySpacing;
		}

		if (_summary._remainingCount > 0)
		{
			// The current one's progress, as ImGui::ProgressBar draws it
			const float  barHeight = Max(4.0f, ImGui::GetFontSize() * 0.5f);
			const ImRect bar(ImVec2(right - SummaryBarWidth, min.y + (height - barHeight) * 0.5f), ImVec2(right, min.y + (height + barHeight) * 0.5f));
			float        fillStart = 0.0f;
			float        fillEnd = Clamp(_summary._currentPercent, 0.0f, 1.0f);
			if (_summary._currentPercent < 0.0f) // Not known: going back and forth
			{
				constexpr float fillWidth = 0.2f;
				fillStart = ImFmod(static_cast<float>(ImGui::GetTime()), 1.0f) * (1.0f + fillWidth) - fillWidth;
				fillEnd = ImSaturate(fillStart + fillWidth);
				fillStart = ImSaturate(fillStart);
			}
			drawList->AddRectFilled(bar.Min, bar.Max, ImGui::GetColorU32(ImGuiCol_FrameBg), style.FrameRounding);
			const float fillStartX = ImLerp(bar.Min.x, bar.Max.x, fillStart);
			const float fillEndX = ImLerp(bar.Min.x, bar.Max.x, fillEnd);
			if (fillStartX < fillEndX)
			{
				ImGui::RenderRectFilledInRangeH(drawList, bar, ImGui::GetColorU32(ImGuiCol_PlotHistogram), fillStartX, fillEndX, style.FrameRounding);
			}
			right = bar.Min.x - SummarySpacing;

			// The count, then the current one's name, cut to what is left
			std::snprintf(text, sizeof(text), RemainingFormat, _summary._remainingCount);
			drawList->AddText(ImVec2(left, textY), textColor, text);
			left += ReservedWidth(text, RemainingReserved) + SummarySpacing;
			if (left < right)
			{
				ImGui::RenderTextEllipsis(drawList, ImVec2(left, textY), ImVec2(right, max.y), right, _summary._currentName.CStr(), nullptr, nullptr);
			}
		}
		else if (_summary._lastFinishedName.Empty() == false)
		{
			// The one finished last: since when, its status, its name, cut to what is left
			FormatAgo(_summary._lastFinishedSeconds, text, sizeof(text));
			drawList->AddText(ImVec2(right - ImGui::CalcTextSize(text).x, textY), disabledColor, text);
			right -= ReservedWidth(text, AgoReserved) + SummarySpacing;

			ImU32       statusColor;
			const char* statusIcon = GetStatusIcon(_summary._lastFinishedStatus, statusColor);
			drawList->AddText(ImVec2(left, textY), statusColor, statusIcon);
			left += ImGui::CalcTextSize(statusIcon).x + SummaryIconSpacing;
			if (left < right)
			{
				// Greyed, informative only, unless it failed: that wants attention
				const bool failed = (_summary._lastFinishedStatus == TaskStatus::Failed);
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(failed ? ImGuiCol_Text : ImGuiCol_TextDisabled));
				ImGui::RenderTextEllipsis(drawList, ImVec2(left, textY), ImVec2(right, max.y), right, _summary._lastFinishedName.CStr(), nullptr, nullptr);
				ImGui::PopStyleColor();
			}
		}
		else
		{
			drawList->AddText(ImVec2(left, textY), disabledColor, Idle); // Informative only, as the one finished last
		}

		// What may be cut, in full
		if (hovered && (_summary._remainingCount > 0 || _summary._lastFinishedName.Empty() == false))
		{
			ImGui::BeginTooltip();
			if (_summary._remainingCount > 0)
			{
				ImGui::Text("%u remaining, now: %s", _summary._remainingCount, _summary._currentName.CStr());
			}
			else
			{
				FormatAgo(_summary._lastFinishedSeconds, text, sizeof(text));
				ImGui::Text("Last: %s, %s %s", _summary._lastFinishedName.CStr(), GetStatusName(_summary._lastFinishedStatus), text);
			}
			if (_summary._failedCount > 0)
			{
				ImGui::Text("%u failed", _summary._failedCount);
			}
			ImGui::EndTooltip();
		}
		return clicked;
	}

	/// @brief
	/// @param task
	/// @return
	bool TaskTrackerWindow::DrawTask(const Task& task) const
	{
		bool deleted = false;
		bool finished = task.IsFinished();

		if (finished)
		{
			ImVec4 bgCol = ImGui::GetStyleColorVec4(ImGuiCol_ChildBg);
			bgCol.x *= 0.75f;
			bgCol.y *= 0.75f;
			bgCol.z *= 0.75f;
			//bgCol.w *= 0.5f;
			ImGui::PushStyleColor(ImGuiCol_ChildBg, bgCol);
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.75f);
		}
		if (ImGui::BeginChild(ImGui::GetID(&task), ImVec2(0.0f, 0.0f), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_Borders))
		{
			float availableWidth = ImGui::GetContentRegionAvail().x + ImGui::GetStyle().WindowPadding.x;
			static constexpr float progressBarWidth = 100.0f;
			float progressBarPosX = availableWidth - progressBarWidth;

			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(task.name.CStr());

			if (finished)
			{
				ImGui::SameLine(progressBarPosX - ImGui::GetStyle().ItemSpacing.x - CalculateButtonSize(ICON_MDI_DELETE).x);
				deleted = ImGui::Button(ICON_MDI_DELETE);
			}
			else if (task.cancelCallback)
			{
				ImGui::SameLine(progressBarPosX - ImGui::GetStyle().ItemSpacing.x - CalculateButtonSize(ICON_MDI_CANCEL).x);
				ImGui::Button(ICON_MDI_CANCEL);
			}

			ImGui::SameLine(progressBarPosX);
			if (finished)
			{
				ImGui::BeginDisabled();
			}
			ImGui::AlignTextToFramePadding();
			if (finished)
			{
				// Over: still. Full once succeeded, otherwise where it stopped (empty if its progress wasn't known)
				const float percent = (task.status == TaskStatus::Succeeded) ? 1.0f : Max(task.percent, 0.0f);
				ImGui::ProgressBar(percent, ImVec2(progressBarWidth, 0.0f));
			}
			else if (task.percent < 0.0f) // Not known: going back and forth
			{
				ImGui::ProgressBar(-1.0f * ImGui::GetTime(), ImVec2(progressBarWidth, 0.0f));
			}
			else
			{
				ImGui::ProgressBar(task.percent, ImVec2(progressBarWidth, 0.0f));
			}
			if (finished)
			{
				ImGui::EndDisabled();
			}

			if (task.status == TaskStatus::Succeeded)
			{
				ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(0, 255, 0, 255));
				ImGui::TextUnformatted(ICON_MDI_CHECK);
				ImGui::PopStyleColor();
				ImGui::SameLine();
				ImGui::BeginDisabled();
				ImGui::TextUnformatted("Succeeded");
			}
			else if (task.status == TaskStatus::Failed)
			{
				ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 0, 0, 255));
				ImGui::TextUnformatted(ICON_MDI_CLOSE);
				ImGui::PopStyleColor();
				ImGui::SameLine();
				ImGui::BeginDisabled();
				ImGui::TextUnformatted("Failed");
			}
			else if (task.status == TaskStatus::Canceled)
			{
				ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 200, 10, 255));
				ImGui::TextUnformatted(ICON_MDI_CANCEL);
				ImGui::PopStyleColor();
				ImGui::SameLine();
				ImGui::BeginDisabled();
				ImGui::TextUnformatted("Canceled");
			}
			else
			{
				ImGui::BeginDisabled();
				ImGui::TextUnformatted(task.description.CStr());
			}
			if (task.remainingTime >= 0.0f)
			{
				String timeLeft = String::Format("%us left", (uint32_t)task.remainingTime);
				ImGui::SameLine(availableWidth - ImGui::CalcTextSize(timeLeft.CStr()).x);
				ImGui::TextUnformatted(timeLeft.CStr());
			}
			ImGui::EndDisabled();
		}
		ImGui::EndChild();
		if (finished)
		{
			ImGui::PopStyleVar();
			ImGui::PopStyleColor();
		}
		return deleted;
	}
}
