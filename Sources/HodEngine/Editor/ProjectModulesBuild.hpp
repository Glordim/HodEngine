#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Core/Output/OutputBucket.hpp>
#include <HodEngine/GameSystems/Job/BackgroundJob.hpp>

#include <atomic>
#include <cstdint>

namespace hod::inline editor
{
	/// @brief The project's modules built for the editor, on a thread of the BackgroundScheduler: its CMakeLists generated, configured, built (see
	/// Project::GenerateProjectCMakeLists, ConfigureProjectModules, BuildProjectModules), what each step prints kept to be shown. By the missing project
	/// module modal when the project opens, by Hot Reload (see Editor::StartHotReload)
	class HOD_EDITOR_API ProjectModulesBuild : public BackgroundJob
	{
	public:
		enum class Step : uint8_t
		{
			Prepare, // Its CMakeLists
			Configure,
			Build,

			Count
		};

		enum class StepStatus : uint8_t
		{
			Pending,
			Running,
			Succeeded,
			Failed,

			Count
		};

	public:
		ProjectModulesBuild() = default;
		/// @brief Once it is over: not started, canceled; started, waited for
		~ProjectModulesBuild() override;

	public:
		/// @brief From the main thread: its steps pending again, its output cleared, pushed (Normal). The previous build waited for first: it may still
		/// be returning after its last step
		void Start();

		/// @brief From any thread
		StepStatus GetStepStatus(Step step) const;
		/// @brief One of its steps failed: it stops there
		bool       HasFailed() const;
		/// @brief Its last step succeeded: the modules are built
		bool       HasSucceeded() const;

		/// @brief Its steps, one line each, then what they printed (CMake's output), as ImGui widgets
		void DrawSteps() const;
		void DrawOutput() const;

	protected:
		void Execute() override;

	private:
		std::atomic<StepStatus> _stepStatuses[static_cast<uint32_t>(Step::Count)] = {}; // Written by its thread
		OutputBucket            _output;                                                 // What its thread prints
	};
}
