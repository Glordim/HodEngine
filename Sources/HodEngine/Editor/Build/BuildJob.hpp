#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Core/Output/OutputBucket.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/GameSystems/Job/BackgroundJob.hpp>

#include <atomic>
#include <cstdint>

namespace hod::inline editor
{
	class TaskTracker;

	/// @brief A build in the editor, on a thread of the BackgroundScheduler, in steps (its subclass's, each one's status read from any thread), what
	/// it prints kept to be shown (CMake's output): the project's modules (ProjectModulesBuild), an application (ApplicationBuild). Shown by a
	/// BuildWindow, followed by a task of the TaskTracker when it is given one
	class HOD_EDITOR_API BuildJob : public BackgroundJob
	{
	public:
		enum class StepStatus : uint8_t
		{
			Pending,
			Running,
			Succeeded,
			Failed,

			Count
		};

		static constexpr uint32_t MaxStepCount = 8;

	public:
		BuildJob() = default;
		/// @brief Once it is over: not started, canceled; started, waited for
		~BuildJob() override;

	public:
		/// @brief From the main thread: its steps pending again, its output cleared, its first steps run (see RunMainThreadSteps), then pushed
		/// (Normal). The previous build waited for first: it may still be returning after its last step
		/// @param taskTracker Not null: the task (its id) following it, running, its description the step it is at, succeeded or failed once over
		void Start(TaskTracker* taskTracker = nullptr, uint64_t task = 0);

		/// @brief Pushed, not over yet
		bool IsBuilding() const;
		/// @brief One of its steps failed: it stops there
		bool HasFailed() const;
		/// @brief Each of its steps succeeded
		bool HasSucceeded() const;

		/// @brief From any thread
		uint32_t    GetStepCount() const;
		const char* GetStepName(uint32_t step) const;
		StepStatus  GetStepStatus(uint32_t step) const;

		/// @brief What its steps printed (CMake's output), read under its lock (OutputBucket::GetLock)
		const OutputBucket& GetOutput() const;

		/// @brief Its steps, one line each, then what they printed, as ImGui widgets
		void DrawSteps() const;
		void DrawOutput() const;

	protected:
		/// @brief Its steps, in their order, by its constructor (never changed afterwards)
		/// @return Its index, the one RunStep takes
		uint32_t AddStep(const char* name);

		/// @brief By RunMainThreadSteps and ExecuteSteps: the step done by function (returning whether it succeeded), its status following
		/// @return It succeeded: the next one may run
		template<typename Function>
		bool RunStep(uint32_t step, Function&& function);

		/// @brief Its first steps, those reading what only the main thread may (the asset database), run by Start before it is pushed (see RunStep)
		/// @return false: one failed, it isn't pushed
		virtual bool RunMainThreadSteps();
		/// @brief Its other steps, one after the other, on a thread of the BackgroundScheduler, stopping at the first that fails (see RunStep)
		virtual void ExecuteSteps() = 0;

		void Execute() final;

	private:
		void BeginStep(uint32_t step);
		void EndStep(uint32_t step, bool succeeded);
		/// @brief Its task succeeded or failed
		void Finish();

	private:
		Vector<const char*>     _stepNames;
		std::atomic<StepStatus> _stepStatuses[MaxStepCount] = {}; // Written by the thread running it
		OutputBucket            _output;                          // What that thread prints

		// Set by Start before it is pushed
		TaskTracker* _taskTracker = nullptr;
		uint64_t     _task = 0;
	};

	template<typename Function>
	bool BuildJob::RunStep(uint32_t step, Function&& function)
	{
		BeginStep(step);
		const bool succeeded = function();
		EndStep(step, succeeded);
		return succeeded;
	}
}
