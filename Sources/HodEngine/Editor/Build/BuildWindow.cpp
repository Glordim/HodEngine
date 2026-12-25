#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Build/BuildWindow.hpp"

#include "HodEngine/Editor/Build/BuildJob.hpp"

#include <HodEngine/ImGui/DearImGui/imgui.h>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>
#include <HodEngine/ImGui/Helper.hpp>
#include <HodEngine/Window/Dialog/PlatformDialog.hpp>

namespace hod::inline editor
{
	/// @brief
	/// @param title
	BuildWindow::BuildWindow(const char* title)
	: _title(title)
	{
	}

	/// @brief
	void BuildWindow::Open()
	{
		_open = true;
		_focus = true;
	}

	/// @brief
	void BuildWindow::Close()
	{
		_open = false;
	}

	/// @brief
	/// @return
	bool BuildWindow::IsOpen() const
	{
		return _open;
	}

	/// @brief
	/// @param build
	/// @param building
	/// @param failed
	/// @param succeeded
	/// @param retryDisabledReason
	/// @param outputFolder
	/// @return
	bool BuildWindow::Draw(const BuildJob& build, std::string_view building, std::string_view failed, std::string_view succeeded, const char* retryDisabledReason,
	                       const Path& outputFolder)
	{
		if (_open == false)
		{
			return false;
		}

		bool retry = false;
		ImGui::SetNextWindowSize(ImVec2(900.0f, 500.0f), ImGuiCond_Appearing);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (_focus)
		{
			_focus = false;
			ImGui::SetNextWindowFocus();
		}
		if (ImGui::Begin(_title, &_open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking))
		{
			ImGui::AlignTextToFramePadding();
			if (build.IsBuilding()) // Read first: once it isn't, its steps are over
			{
				ImGui::Text(ICON_MDI_TIMER_SAND " %.*s", static_cast<int>(building.size()), building.data());
			}
			else if (build.HasFailed())
			{
				ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), ICON_MDI_CLOSE_CIRCLE " %.*s", static_cast<int>(failed.size()), failed.data());
				ImGui::SameLine();
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - CalculateButtonSize("Retry").x);
				ImGui::BeginDisabled(retryDisabledReason != nullptr);
				retry = ImGui::Button("Retry");
				ImGui::EndDisabled();
				if (retryDisabledReason != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
				{
					ImGui::SetTooltip("%s", retryDisabledReason);
				}
			}
			else if (build.HasSucceeded())
			{
				ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), ICON_MDI_CHECK_CIRCLE " %.*s", static_cast<int>(succeeded.size()), succeeded.data());
				if (outputFolder.Empty() == false)
				{
					constexpr const char* openFolder = ICON_MDI_FOLDER_OPEN " Open folder";
					ImGui::SameLine();
					ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - CalculateButtonSize(openFolder).x);
					if (ImGui::Button(openFolder))
					{
						OpenExplorerAtPath(outputFolder);
					}
					ImGui::SetItemTooltip("%s", outputFolder.GetString().CStr());
				}
			}

			build.DrawSteps();
			if (ImGui::BeginChild("Output", ImVec2(0.0f, -1.0f), ImGuiChildFlags_FrameStyle))
			{
				build.DrawOutput();
			}
			ImGui::EndChild();
		}
		ImGui::End();
		return retry;
	}
}
