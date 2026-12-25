#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Editor/TaskTracker/TaskTracker.hpp>
#include <HodEngine/ImGui/Window/Window.hpp>

namespace hod::inline editor
{
	/// @brief
	class HOD_EDITOR_API TaskTrackerWindow : public imgui::Window
	{
		REFLECTED_CLASS(TaskTrackerWindow, imgui::Window)

	public:
		TaskTrackerWindow();
		~TaskTrackerWindow() override = default;

	public:
		bool Draw() override;
		void DrawContent() override;

		/// @brief The button opening it, in the editor's bottom bar (see TaskTracker::GetSummary): the tasks remaining, the current one's name
		/// and progress; none going on, the one finished last, since when; none, Tasks. Then the failed ones until they are removed. As wide
		/// as its content, its most stable parts at its right, its text going left (the bottom bar's rule, see CLAUDE.md)
		/// @return Its width this frame, maxWidth at most (before DrawSummaryButton, which draws it so)
		float LayoutSummaryButton(float maxWidth);
		/// @return It was clicked. Never without any task: nothing to open, inactive
		bool  DrawSummaryButton(float height);

	private:
		/// @param shown Its show button was clicked (see Task::showCallback)
		/// @return Its delete button was clicked
		bool DrawTask(const Task& task, bool& shown) const;

	private:
		// The bottom bar's button (see LayoutSummaryButton)
		TaskTracker::Summary _summary;
		float                _summaryWidth = 0.0f;
		float                _busyWidth = 0.0f; // Only grows while tasks go on: their names don't shake its left edge. 0 once idle
	};
}
