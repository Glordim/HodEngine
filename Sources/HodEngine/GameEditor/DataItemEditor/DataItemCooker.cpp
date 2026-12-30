#include "HodEngine/GameEditor/Pch.hpp"
#include "HodEngine/GameEditor/DataItemEditor/DataItemCooker.hpp"

#include "HodEngine/Editor/Asset.hpp"
#include "HodEngine/Editor/AssetContainer.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"
#include "HodEngine/GameSystems/Resource/ResourceVariant.hpp"
#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Document/DocumentReaderJson.hpp"
#include "HodEngine/Core/Document/DocumentWriterJson.hpp"
#include "HodEngine/Core/Serialization/Serializer.hpp"
#include "HodEngine/Game/DataStruct/DataStruct.hpp"
#include "HodEngine/Game/DataStruct/DataStructFactory.hpp"

#include <cstring>
#include <utility>

namespace hod::inline editor
{
	bool DataItemCooker::FillDataBlock(const Asset& asset, uint32_t /*platforms*/, uint8_t /*configs*/, uint32_t /*languages*/)
	{
		AssetContainer assetContainer;
		if (assetContainer.Load(asset.GetPath()) == false)
		{
			OUTPUT_ERROR("DataItemCooker: can't load the asset");
			return false;
		}

		const AssetContainer::DataBlockInfo* settingsDataBlock = assetContainer.FindDataBlock("Settings");
		if (settingsDataBlock == nullptr)
		{
			OUTPUT_ERROR("DataItemCooker: missing 'Settings' data block");
			return false;
		}

		Vector<uint8_t> settingsData;
		settingsData.Resize(settingsDataBlock->_uncompressedSize);
		if (settingsDataBlock->_stream->Read(settingsData.Data(), settingsData.Size()) != settingsData.Size())
		{
			OUTPUT_ERROR("DataItemCooker: can't read 'Settings' data block");
			return false;
		}

		// Its data's references, of their kinds: read as DataItemResource reads it, its struct known while its module is loaded
		Vector<char> json;
		json.Resize(settingsData.Size() + 1);
		std::memcpy(json.Data(), settingsData.Data(), settingsData.Size());
		json[settingsData.Size()] = '\0'; // Read up to it
		Document           document;
		DocumentReaderJson documentReader;
		if (documentReader.Read(document, json.Data(), settingsData.Size()) == false)
		{
			OUTPUT_ERROR("DataItemCooker: can't read 'Settings' data block");
			return false;
		}
		DataStruct* data = Serializer::DeserializeWithType<DataStruct>(document.GetRootNode(),
		                                                               [](RttiType type) { return DataStructFactory::GetInstance()->FindReflectionDescriptor(type); });
		if (data != nullptr)
		{
			Vector<const ResourceRefBase*> references;
			ResourceRefBase::CollectReferences(data->GetReflectionDescriptorV(), data, references, ReferenceFilter::All);
			AddDependencies(references);
			data->GetReflectionDescriptorV().DeleteInstance(data);
		}
		else
		{
			OUTPUT_WARNING("DataItemCooker: its data struct {} isn't known (its module isn't loaded): its references taken as soft", Serializer::ReadType(document.GetRootNode()));
			AddDependencies(document.GetRootNode(), DependencyKind::Soft);
		}

		Stream& settingsStream =
			AddDataBlockStream("Settings", false, std::to_underlying(Platform::All), std::to_underlying(Config::All), std::to_underlying(ResourceVariant::Language::All));
		DocumentWriterJson documentWriter(DocumentWriterJson::Style::Compact); // Only read by DataItemResource, the asset's own text indented
		if (documentWriter.Write(document, settingsStream) == false)
		{
			OUTPUT_ERROR("DataItemCooker: unable to write 'Settings' data block");
			return false;
		}

		return true;
	}
}
