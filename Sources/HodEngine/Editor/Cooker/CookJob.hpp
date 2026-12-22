#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/GameSystems/Job/BackgroundJob.hpp>
#include <cstdint>
#include <memory>

namespace hod::inline editor
{
	class Asset;

	/// @brief Cooks an asset on a thread of the BackgroundScheduler (Editor::Cook): a copy of it, taken when the job is created, on the database's thread
	/// (Asset::CreateSnapshot). The asset itself may change or go meanwhile
	class HOD_EDITOR_API CookJob : public BackgroundJob
	{
	public:
		CookJob(const Path& asset, uint8_t platforms, uint8_t configs, uint32_t languages);
		CookJob(const Asset& asset, uint8_t platforms, uint8_t configs, uint32_t languages);

	protected:
		void Execute() override;

	private:
		Path _assetPath;
		std::shared_ptr<Asset> _asset; // The copy, null if there was none
		uint64_t _taskId = 0;

		uint8_t _platforms = 0;
		uint8_t _configs = 0;
		uint32_t _languages = 0;
	};
}
