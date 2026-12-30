#include "HodEngine/UIEditor/Pch.hpp"
#include "HodEngine/UIEditor/UIPrefabEditor/UIPrefabCooker.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/UI/PrefabInstance.hpp"
#include "HodEngine/UIEditor/UIPrefabEditor/UIPrefabEditorTab.hpp"

#include "HodEngine/Editor/Asset.hpp"
#include "HodEngine/Editor/AssetContainer.hpp"

#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>

namespace hod::inline editor
{
	bool UIPrefabCooker::FillDataBlock(const Asset& asset, uint32_t /*platforms*/, uint8_t /*configs*/, uint32_t /*languages*/)
	{
		AssetContainer assetContainer;
		if (assetContainer.Load(asset.GetPath()) == false)
		{
			OUTPUT_ERROR("UIPrefabCooker: can't load the asset");
			return false;
		}

		const AssetContainer::DataBlockInfo* nodesDataBlock = assetContainer.FindDataBlock("Nodes");
		if (nodesDataBlock == nullptr)
		{
			OUTPUT_ERROR("UIPrefabCooker: missing 'Nodes' data block");
			return false;
		}

		Document document;
		DocumentReaderJson documentReader;
		if (documentReader.Read(document, *nodesDataBlock->_stream) == false)
		{
			OUTPUT_ERROR("UIPrefabCooker: can't read 'Nodes' data block");
			return false;
		}

		// The prefabs of its instances: needed to instantiate them
		Vector<UID> prefabs;
		PrefabInstance::CollectPrefabs(document.GetRootNode(), prefabs);
		for (const UID& prefab : prefabs)
		{
			AddDependency(prefab, DependencyKind::Mandatory);
		}
		// @warning Soft, their kind not known (see SceneCooker): its nodes' references, its instances' overrides, its states' and animations' values
		// (these ones are soft at runtime too: loaded when first applied)
		AddDependencies(document.GetRootNode(), DependencyKind::Soft);
		// A prefab renamed outside of the editor, or saved before its root was named after it, isn't renamed in its file yet
		UIPrefabEditorTab::NamePrefabRootAfterAsset(document, asset.GetName());

		Stream& nodesStream = AddDataBlockStream("Nodes", false, std::to_underlying(Platform::All), std::to_underlying(Config::All), std::to_underlying(ResourceVariant::Language::All));
		DocumentWriterJson documentWriter(DocumentWriterJson::Style::Compact);
		if (documentWriter.Write(document, nodesStream) == false)
		{
			OUTPUT_ERROR("UIPrefabCooker: unable to write 'Nodes' data block");
			return false;
		}
		return true;
	}
}
