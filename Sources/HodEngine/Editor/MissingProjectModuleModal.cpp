#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Editor.hpp"
#include "HodEngine/Editor/MissingProjectModuleModal.hpp"
#include "HodEngine/Editor/TitleBar.hpp"
#include "HodEngine/Editor/Plugins/PluginsWindow.hpp"

#include <HodEngine/ImGui/DearImGui/imgui.h>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>
#include <HodEngine/ImGui/ImGuiManager.hpp>

#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Window/Desktop/DesktopWindow.hpp"

#include <format>

namespace hod::inline editor
{
	DESCRIBE_REFLECTED_CLASS(MissingProjectModuleModal) {}

	/// @brief
	MissingProjectModuleModal::MissingProjectModuleModal()
	: _pluginsDisabledSinceLastBuild(Project::GetInstance()->GetPluginsDisabledSinceLastBuild()) // The plugins change with a restart only: a new modal
	{
		DesktopWindow* mainWindow = static_cast<DesktopWindow*>(ImGuiManager::GetInstance()->GetMainWindow());
		mainWindow->SetSize(800, 600);
		mainWindow->CenterToScreen();
	}

	/// @brief
	bool MissingProjectModuleModal::Draw()
	{
		// Viewports are enabled: positions are in screen space, so stick to the main viewport (the OS window)
		ImGuiViewport* mainViewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(mainViewport->Pos);
		ImGui::SetNextWindowSize(mainViewport->Size);
		ImGui::SetNextWindowViewport(mainViewport->ID);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);

		if (ImGui::Begin("MissingProjectModuleModal", nullptr, ImGuiWindowFlags_NoDecoration))
		{
			TitleBar::DrawAtTopOfWindow("HodEngine");
			DrawContent();
		}
		ImGui::End();

		ImGui::PopStyleVar();

		return true;
	}

	/// @brief
	void MissingProjectModuleModal::DrawContent()
	{
		// Started once the modal is drawn: the editor shows what it does from the start
		if (_generationStarted == false)
		{
			_generationStarted = true;
			_build.Start();
		}

		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Building the project's modules:");

		bool failed = _build.HasFailed();
		if (failed)
		{
			// The game code may use a plugin the project disables now: re-enable it from there (the editor restarts)
			ImGui::SameLine();
			float buttonsWidth = ImGui::CalcTextSize("Plugins...").x + ImGui::CalcTextSize("Retry").x + ImGui::GetStyle().FramePadding.x * 4.0f + ImGui::GetStyle().ItemSpacing.x;
			ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - buttonsWidth);
			if (ImGui::Button("Plugins..."))
			{
				PluginsWindow::Open();
			}
			ImGui::SameLine();
			if (ImGui::Button("Retry"))
			{
				_build.Start();
			}
		}

		_build.DrawSteps();

		// An enabled plugin is linked and its headers are there: the code uses it without declaring it, disabling it is the first suspect
		if (failed && _pluginsDisabledSinceLastBuild.Empty() == false)
		{
			String plugins;
			for (const String& plugin : _pluginsDisabledSinceLastBuild)
			{
				plugins += plugins.Empty() ? "" : ", ";
				plugins += plugin;
			}
			ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), ICON_MDI_ALERT " Disabled since the last build: %s. If the project's code uses them, enable them again (Plugins...) or remove what uses them from the code.", plugins.CStr());
		}

		if (ImGui::BeginChild("Output", ImVec2(0.0f, -1.0f), ImGuiChildFlags_FrameStyle))
		{
			_build.DrawOutput();
		}
		ImGui::EndChild();

		if (_build.HasSucceeded())
		{
			if (Editor::GetInstance()->LoadEditor() == false)
			{
				exit(EXIT_FAILURE);
			}
		}
	}
}
