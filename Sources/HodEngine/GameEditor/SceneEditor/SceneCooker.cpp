#include "HodEngine/GameEditor/Pch.hpp"
#include "HodEngine/GameEditor/SceneEditor/SceneCooker.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Game/SceneSerializer.hpp"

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
		// @warning The kinds of its dependencies aren't known here, all are soft, the set complete (a build takes them all). A UID in its document
		// is written the same by a ResourceRef (mandatory) and a SoftResourceRef (soft), and an instance's override names a property of a component
		// of its prefab, whose type the scene doesn't say. Taking them as mandatory would load, with a level, the next one its door overrides
		// (a SoftResourceRef), then the one after...; as soft, a preload misses the ResourceRef among them (a sprite overridden): loaded as before,
		// by reading the scene, not ahead. To find before a preload uses the mandatory ones (TODO.txt): a typed walk of the document, the type of
		// a component by its "Type", the one an override names by the document of its prefab's asset
		AddDependencies(document.GetRootNode(), DependencyKind::Soft); // Its components' references, its instances' overrides
		
		Stream& entitiesStream = AddDataBlockStream("Entities", false, std::to_underlying(Platform::All), std::to_underlying(Config::All), std::to_underlying(ResourceVariant::Language::All));
		DocumentWriterJson documentWriter(DocumentWriterJson::Style::Compact);
		if (documentWriter.Write(document, entitiesStream) == false)
		{
			OUTPUT_ERROR("SceneCooker: unable to write 'Entities' data block");
			return false;
		}
		return true;
	}
}
