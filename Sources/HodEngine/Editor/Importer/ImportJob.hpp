#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/GameSystems/Job/BackgroundJob.hpp>
#include <cstdint>

namespace hod::inline editor
{
	/// @brief Imports a source file on a thread of the BackgroundScheduler (Editor::Import)
	class HOD_EDITOR_API ImportJob : public BackgroundJob
	{
	public:
		ImportJob(const Path& sourceFilePath, const Path& destinationDirPath);

	protected:
		void Execute() override;

	private:
		Path _sourceFilePath;
		Path _destinationDirPath;
		uint64_t _taskId = 0;
	};
}
