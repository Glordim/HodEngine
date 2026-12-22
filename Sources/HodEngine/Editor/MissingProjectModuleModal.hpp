#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/ImGui/Window/Modal.hpp>
#include <HodEngine/Editor/Project.hpp>
#include <HodEngine/Core/Output/OutputBucket.hpp>
#include <HodEngine/GameSystems/Job/BackgroundJob.hpp>

#include <atomic>

namespace hod::inline editor
{
	class EditorReflectedObject;

	/// @brief 
	class HOD_EDITOR_API MissingProjectModuleModal : public Modal
	{
		REFLECTED_CLASS(MissingProjectModuleModal, Window)

		enum class StepStatus
		{
			Pending,
			Running,
			Succeeded,
			Failed,

			Count
		};

		/// @brief Builds the project's modules on a thread of the BackgroundScheduler
		class GenerationJob : public BackgroundJob
		{
		public:
			explicit GenerationJob(MissingProjectModuleModal& modal)
			: _modal(modal)
			{
			}

		protected:
			void Execute() override;

		private:
			MissingProjectModuleModal& _modal;
		};

	public:

					MissingProjectModuleModal();
					/// @brief Once its job is over: not started, canceled; started, waited for
					~MissingProjectModuleModal() override;

	public:

		bool		Draw() override;
		void		DrawContent() override;

	private:

		void		DrawStep(const char* step, StepStatus stepStatus);
		void		DrawOutputs() const;

		void		Generate();

	private:

		bool		_generationStarted = false;

		// Written by the job, read by the main thread
		std::atomic<StepStatus>	_prepareResult = StepStatus::Pending;
		std::atomic<StepStatus>	_configureResult = StepStatus::Pending;
		std::atomic<StepStatus>	_buildResult = StepStatus::Pending;

		OutputBucket _outputBucket;

		Vector<String> _pluginsDisabledSinceLastBuild; // Shown if the build fails (see Project::GetPluginsDisabledSinceLastBuild)

		GenerationJob _generationJob;
	};
}
