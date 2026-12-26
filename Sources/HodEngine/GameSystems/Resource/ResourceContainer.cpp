#include "HodEngine/GameSystems/Pch.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"
#include "HodEngine/Core/Stream/CompressionStream.hpp"
#include "HodEngine/Core/Stream/Stream.hpp"
#include "HodEngine/GameSystems/Resource/ResourceContainer.hpp"

#include "HodEngine/Core/Hash.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/Stream/FileStream.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace hod::inline gamesystems
{
	const uint8_t ResourceContainer::MAGIC[8] = { 'H', 'R', 'E', 'S', 'R', 'C', '\0', '\0' };

	/// @brief Read the fixed Header
	/// @param stream
	/// @param header
	/// @return
	bool ResourceContainer::ReadHeader(Stream& stream, Header& header)
	{
		if (stream.Read(&header, sizeof(header)) != sizeof(header))
		{
			OUTPUT_ERROR("ResourceContainer::ReadHeader: read failed");
			return false;
		}

		if (std::memcmp(header.magic, MAGIC, sizeof(MAGIC)) != 0)
		{
			OUTPUT_ERROR("ResourceContainer::ReadHeader: invalid magic number");
			return false;
		}

		if (header.formatVersion != FORMAT_VERSION)
		{
			OUTPUT_ERROR("ResourceContainer::ReadHeader: unsupported format version {}", header.formatVersion);
			return false;
		}

		_type = header.type;
		_assetContentHash = header.assetContentHash;
		_cookerVersion = header.cookerVersion;
		_mandatoryDependencyCount = header.mandatoryDependencyCount;
		_softDependencyCount = header.softDependencyCount;

		return true;
	}

	/// @brief Read only the fixed Header, for fast scans
	/// @param path
	/// @return
	bool ResourceContainer::LoadHeader(const Path& path)
	{
		FileStream fileStream;
		if (fileStream.Open(path) == false)
		{
			OUTPUT_ERROR("ResourceContainer::LoadHeader: can't open {}", path);
			return false;
		}

		Header header;
		return ReadHeader(fileStream, header);
	}

	/// @brief
	/// @param path
	/// @param filter
	/// @return
	bool ResourceContainer::LoadDependencies(const Path& path, ReferenceFilter filter)
	{
		FileStream fileStream;
		if (fileStream.Open(path) == false)
		{
			OUTPUT_ERROR("ResourceContainer::LoadDependencies: can't open {}", path);
			return false;
		}

		Header header;
		if (ReadHeader(fileStream, header) == false)
		{
			return false;
		}

		// Right after the header: the mandatory ones first
		const uint32_t   softCount = (filter == ReferenceFilter::All) ? header.softDependencyCount : 0;
		const uint32_t   count = header.mandatoryDependencyCount + softCount;
		Vector<uint64_t> values;
		values.Resize(2 * count);
		if (count > 0 && fileStream.Read(values.Data(), count * DependencySize) != count * DependencySize)
		{
			OUTPUT_ERROR("ResourceContainer::LoadDependencies: read failed in {}", path);
			return false;
		}

		_mandatoryDependencies.Clear();
		_softDependencies.Clear();
		_mandatoryDependencies.Reserve(header.mandatoryDependencyCount);
		_softDependencies.Reserve(softCount);
		for (uint32_t index = 0; index < count; ++index)
		{
			const UID uid(values[2 * index], values[2 * index + 1]);
			if (index < header.mandatoryDependencyCount)
			{
				_mandatoryDependencies.PushBack(uid);
			}
			else
			{
				_softDependencies.PushBack(uid);
			}
		}
		return true;
	}

	/// @brief Read the whole resource (Header + Data)
	/// @param path
	/// @return
	bool ResourceContainer::Load(const Path& path)
	{
		FileStream fileStream;
		if (fileStream.Open(path) == false)
		{
			OUTPUT_ERROR("ResourceContainer::Load: can't open {}", path);
			return false;
		}

		Header header;
		if (ReadHeader(fileStream, header) == false)
		{
			return false;
		}

		// Its table after the dependencies, not read (see LoadDependencies)
		const uint32_t dataBlockCount = header.dataBlockCount;
		fileStream.Seek(static_cast<uint32_t>(sizeof(Header)) + (header.mandatoryDependencyCount + header.softDependencyCount) * DependencySize, Stream::SeekOrigin::Begin);

		Vector<DataBlockLocation> dataBlockLocation;
		dataBlockLocation.Resize(dataBlockCount);
		_internalDataBlockStream.Resize(dataBlockCount);
		_dataBlocks.Resize(dataBlockCount);
		fileStream.Read(dataBlockLocation.Data(), sizeof(DataBlockLocation) * dataBlockCount);

		uint32_t compressedCount = 0;
		for (uint32_t i = 0; i < dataBlockCount; ++i)
		{
			if (dataBlockLocation[i].compressed != 0)
			{
				++compressedCount;
			}
		}
		_internalCompressionStream.Reserve(compressedCount);

		for (uint32_t i = 0; i < dataBlockCount; ++i)
		{
			_internalDataBlockStream[i].Open(path);
			_internalDataBlockStream[i].SetRange((uint32_t)dataBlockLocation[i].position, dataBlockLocation[i].size);

			_dataBlocks[i]._hashName = dataBlockLocation[i].hashName;
			_dataBlocks[i]._compressed = dataBlockLocation[i].compressed != 0;
			_dataBlocks[i]._uncompressedSize = dataBlockLocation[i].uncompressedSize;

			if (dataBlockLocation[i].compressed != 0)
			{
				_internalCompressionStream.EmplaceBack(_internalDataBlockStream[i]);
				_dataBlocks[i]._stream = &_internalCompressionStream.Back();
			}
			else
			{
				_dataBlocks[i]._stream = &_internalDataBlockStream[i];
			}
		}
		return true;
	}

	/// @brief Write the whole resource (Header + Data)
	/// @param path
	/// @param tmpDir
	/// @return
	bool ResourceContainer::Save(const Path& path, const Path& tmpDir)
	{
		Path tmpFile = tmpDir / path.Filename();

		FileStream file;
		if (file.Open(tmpFile, FileSystem::OpenMode::Write) == false)
		{
			OUTPUT_ERROR("ResourceContainer::Save: can't open {}", path);
			return false;
		}

		uint32_t dataBlockCount = _dataBlocks.Size();

		Header header;
		std::memcpy(header.magic, MAGIC, sizeof(MAGIC));
		header.formatVersion = FORMAT_VERSION;
		header.cookerVersion = _cookerVersion;
		header.type = _type;
		header.assetContentHash = _assetContentHash;
		header.mandatoryDependencyCount = _mandatoryDependencies.Size();
		header.softDependencyCount = _softDependencies.Size();
		header.dataBlockCount = dataBlockCount;
		file.Write(&header, sizeof(header));

		// The mandatory ones then the soft ones, in one write
		Vector<uint64_t> dependencies;
		dependencies.Reserve(2 * (_mandatoryDependencies.Size() + _softDependencies.Size()));
		for (const Vector<UID>* kind : {&_mandatoryDependencies, &_softDependencies})
		{
			for (const UID& uid : *kind)
			{
				dependencies.PushBack(uid.GetLow());
				dependencies.PushBack(uid.GetHigh());
			}
		}
		if (dependencies.Empty() == false)
		{
			file.Write(dependencies.Data(), dependencies.Size() * static_cast<uint32_t>(sizeof(uint64_t)));
		}

		uint32_t tablePosition = file.GetPosition();
		Vector<DataBlockLocation> dataBlockLocations;
		dataBlockLocations.Resize(dataBlockCount);
		file.Write(dataBlockLocations.Data(), sizeof(DataBlockLocation) * dataBlockCount);

		uint8_t buffer[256 * 1024];
		for (uint32_t i = 0; i < dataBlockCount; ++i)
		{
			dataBlockLocations[i].hashName = _dataBlocks[i]._hashName;
			dataBlockLocations[i].position = file.GetPosition();
			dataBlockLocations[i].compressed = _dataBlocks[i]._compressed ? 1 : 0;
			dataBlockLocations[i].size = 0;

			Stream& realStream = _dataBlocks[i]._compressed ? *static_cast<CompressionStream*>(_dataBlocks[i]._stream)->GetRealStream() : *_dataBlocks[i]._stream;
			realStream.Seek(0, Stream::SeekOrigin::Begin);
			uint32_t readBytes = 0;
			while (true)
			{
				readBytes = realStream.Read(buffer, sizeof(buffer));
				dataBlockLocations[i].size += file.Write(buffer, readBytes);
				if (readBytes != sizeof(buffer))
				{
					break;
				}
			}

			if (dataBlockLocations[i].size == 0)
			{
				OUTPUT_ERROR("ResourceContainer::Save: datablock is empty");
				return false;
			}

			dataBlockLocations[i].uncompressedSize = _dataBlocks[i]._compressed ? static_cast<CompressionStream*>(_dataBlocks[i]._stream)->GetWrittenSize() : dataBlockLocations[i].size;
		}

		file.Seek(tablePosition, Stream::SeekOrigin::Begin);
		file.Write(dataBlockLocations.Data(), sizeof(DataBlockLocation) * dataBlockCount);

		file.Close();
		return FileSystem::GetInstance()->Rename(tmpFile, path);
	}

	uint64_t ResourceContainer::GetType() const
	{
		return _type;
	}

	void ResourceContainer::SetType(uint64_t type)
	{
		_type = type;
	}

	uint32_t ResourceContainer::GetCookerVersion() const
	{
		return _cookerVersion;
	}

	void ResourceContainer::SetCookerVersion(uint32_t cookerVersion)
	{
		_cookerVersion = cookerVersion;
	}

	uint64_t ResourceContainer::GetAssetContentHash() const
	{
		return _assetContentHash;
	}

	void ResourceContainer::SetAssetContentHash(uint64_t assetContentHash)
	{
		_assetContentHash = assetContentHash;
	}

	uint32_t ResourceContainer::GetMandatoryDependencyCount() const
	{
		return _mandatoryDependencyCount;
	}

	uint32_t ResourceContainer::GetSoftDependencyCount() const
	{
		return _softDependencyCount;
	}

	const Vector<UID>& ResourceContainer::GetMandatoryDependencies() const
	{
		return _mandatoryDependencies;
	}

	const Vector<UID>& ResourceContainer::GetSoftDependencies() const
	{
		return _softDependencies;
	}

	void ResourceContainer::SetDependencies(const Vector<UID>& mandatory, const Vector<UID>& soft)
	{
		_mandatoryDependencies = mandatory;
		_softDependencies = soft;
		_mandatoryDependencyCount = mandatory.Size();
		_softDependencyCount = soft.Size();
	}

	const Vector<ResourceContainer::DataBlockInfo>& ResourceContainer::GetDataBlocks() const
	{
		return _dataBlocks;
	}

	const ResourceContainer::DataBlockInfo* ResourceContainer::FindDataBlock(std::string_view name) const
	{
		uint64_t hashName = Hash::ComputeXxh3_64(name.data(), name.size());

		for (const DataBlockInfo& info : _dataBlocks)
		{
			if (info._hashName == hashName)
			{
				return &info;
			}
		}
		return nullptr;
	}

	void ResourceContainer::SetDataBlock(std::string_view name, Stream& stream, bool compressed)
	{
		RemoveDataBlock(name);

		DataBlockInfo info;
		info._hashName = Hash::ComputeXxh3_64(name.data(), name.size());
		info._stream = &stream;
		info._compressed = compressed;

		_dataBlocks.PushBack(std::move(info));
	}

	void ResourceContainer::RemoveDataBlock(std::string_view name)
	{
		uint64_t hashName = Hash::ComputeXxh3_64(name.data(), name.size());

		for (uint32_t i = 0; i < _dataBlocks.Size(); ++i)
		{
			if (_dataBlocks[i]._hashName == hashName)
			{
				_dataBlocks.Erase(i);
				return;
			}
		}
	}
}
