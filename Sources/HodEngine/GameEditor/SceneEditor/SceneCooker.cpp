#include "HodEngine/GameEditor/Pch.hpp"
#include "HodEngine/GameEditor/SceneEditor/SceneCooker.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include "HodEngine/Editor/Asset.hpp"
#include "HodEngine/Editor/AssetContainer.hpp"

#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>

namespace hod::inline editor
{
	/// @brief 
	/// @param path 
	/// @return 
	bool SceneCooker::FillDataBlock(const Asset& asset, uint32_t /*platforms*/, uint8_t /*configs*/, uint32_t /*languages*/)
	{
		AssetContainer assetContainer;
		if (assetContainer.Load(asset.GetPath()) == false)
		{
			OUTPUT_ERROR("SceneCooker: can't load the asset");
			return false;
		}

		const AssetContainer::DataBlockInfo* entitiesDataBlock = assetContainer.FindDataBlock("Entities");
		if (entitiesDataBlock == nullptr)
		{
			OUTPUT_ERROR("SceneCooker: missing 'Entities' data block");
			return false;
		}

		Document document;
		DocumentReaderJson documentReader;
		if (documentReader.Read(document, *entitiesDataBlock->_stream) == false)
		{
			OUTPUT_ERROR("SceneCooker: can't read 'Entities' data block");
			return false;
		}
		
		Stream& entitiesStream = AddDataBlockStream("Entities", false, std::to_underlying(Platform::All), std::to_underlying(Config::All), std::to_underlying(ResourceVariant::Language::All));
		DocumentWriterJson documentWriter;
		if (documentWriter.Write(document, entitiesStream) == false)
		{
			OUTPUT_ERROR("SceneCooker: unable to write 'Entities' data block");
			return false;
		}
		return true;
	}
}
