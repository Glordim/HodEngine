#include "HodEngine/GameEditor/Pch.hpp"
#include "HodEngine/GameEditor/PrefabEditor/PrefabCooker.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Game/SceneSerializer.hpp"

#include "HodEngine/Editor/Asset.hpp"
#include "HodEngine/Editor/AssetContainer.hpp"

#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>

namespace hod::inline editor
{
	bool PrefabCooker::FillDataBlock(const Asset& asset, uint32_t /*platforms*/, uint8_t /*configs*/, uint32_t /*languages*/)
	{
		AssetContainer assetContainer;
		if (assetContainer.Load(asset.GetPath()) == false)
		{
			OUTPUT_ERROR("PrefabCooker: can't load the asset");
			return false;
		}

		const AssetContainer::DataBlockInfo* entitiesDataBlock = assetContainer.FindDataBlock("Entities");
		if (entitiesDataBlock == nullptr)
		{
			OUTPUT_ERROR("PrefabCooker: missing 'Entities' data block");
			return false;
		}

		Document document;
		DocumentReaderJson documentReader;
		if (documentReader.Read(document, *entitiesDataBlock->_stream) == false)
		{
			OUTPUT_ERROR("PrefabCooker: can't read 'Entities' data block");
			return false;
		}

		// The prefabs of its instances: needed to instantiate them
		Vector<UID> prefabs;
		if (const DocumentNode* entitiesNode = document.GetRootNode().GetChild("Entities"); entitiesNode != nullptr)
		{
			SceneSerializer::CollectPrefabs(*entitiesNode, prefabs);
		}
		for (const UID& prefab : prefabs)
		{
			AddDependency(prefab, DependencyKind::Mandatory);
		}
		// @warning Soft, their kind not known: see SceneCooker
		AddDependencies(document.GetRootNode(), DependencyKind::Soft); // Its components' references, its instances' overrides
		
		Stream& entitiesStream = AddDataBlockStream("Entities", false, std::to_underlying(Platform::All), std::to_underlying(Config::All), std::to_underlying(ResourceVariant::Language::All));
		DocumentWriterJson documentWriter(DocumentWriterJson::Style::Compact);
		if (documentWriter.Write(document, entitiesStream) == false)
		{
			OUTPUT_ERROR("PrefabCooker: unable to write 'Entities' data block");
			return false;
		}
		return true;
	}
}
