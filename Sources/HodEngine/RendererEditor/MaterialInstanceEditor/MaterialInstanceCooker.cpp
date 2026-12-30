#include "HodEngine/RendererEditor/Pch.hpp"
#include "HodEngine/RendererEditor/MaterialInstanceEditor/MaterialInstanceCooker.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include "HodEngine/Editor/Asset.hpp"
#include "HodEngine/Editor/AssetContainer.hpp"

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>

namespace hod::inline editor
{
	/// @brief
	/// @param asset
	/// @return
	bool MaterialInstanceCooker::FillDataBlock(const Asset& asset, uint32_t /*platforms*/, uint8_t /*configs*/, uint32_t /*languages*/)
	{
		AssetContainer assetContainer;
		if (assetContainer.Load(asset.GetPath()) == false)
		{
			OUTPUT_ERROR("MaterialInstanceCooker: can't load the asset");
			return false;
		}

		const AssetContainer::DataBlockInfo* settingsDataBlock = assetContainer.FindDataBlock("Settings");
		if (settingsDataBlock == nullptr)
		{
			OUTPUT_ERROR("MaterialInstanceCooker: missing 'Settings' data block");
			return false;
		}

		Document           document;
		DocumentReaderJson documentReader;
		if (documentReader.Read(document, *settingsDataBlock->_stream) == false)
		{
			OUTPUT_ERROR("MaterialInstanceCooker: can't read 'Settings' data block");
			return false;
		}
		AddDependencies(document.GetRootNode(), DependencyKind::Mandatory); // Its material, its textures: its resource is built with them

		Stream& settingsStream = AddDataBlockStream("Settings", false, std::to_underlying(Platform::All), std::to_underlying(Config::All), std::to_underlying(ResourceVariant::Language::All));
		DocumentWriterJson documentWriter(DocumentWriterJson::Style::Compact);
		if (documentWriter.Write(document, settingsStream) == false)
		{
			OUTPUT_ERROR("MaterialInstanceCooker: unable to write 'Settings' data block");
			return false;
		}
		return true;
	}
}
