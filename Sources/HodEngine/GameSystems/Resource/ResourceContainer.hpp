#pragma once
#include "HodEngine/GameSystems/Export.hpp"

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/Stream/CompressionStream.hpp>
#include <HodEngine/Core/Stream/FileStream.hpp>
#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <cstdint>
#include <string_view>

namespace hod::inline gamesystems
{
	enum class ReferenceFilter : uint8_t;

	/// @brief The kind of a dependency of a resource (see ResourceContainer::GetMandatoryDependencies)
	enum class DependencyKind : uint8_t
	{
		Mandatory, // Loaded with it: what it needs to be used
		Soft,      // Known, not loaded with it: loaded when it is used, or never
	};

	/// @brief Binary container for cooked .res files. Everything after its header is found from the header alone:
	///   Header (fixed, 48 bytes): magic, format version, cooker version, type, asset content hash, the counts of the mandatory and soft dependencies
	///   and of the data blocks
	///   Dependencies: the UIDs of the mandatory ones, then of the soft ones (16 bytes each: low, high)
	///   Data block table: a DataBlockLocation per data block (32 bytes)
	///   Data blocks: their content, at the positions the table gives (absolute)
	class HOD_GAME_SYSTEMS_API ResourceContainer
	{
	public:
		struct DataBlockInfo
		{
			uint64_t _hashName = 0;
			Stream*  _stream = nullptr;
			uint32_t _uncompressedSize = 0;
			bool _compressed = false;
		};

	public:
		static constexpr uint32_t FORMAT_VERSION = 1;

	public:
		ResourceContainer() = default;
		~ResourceContainer() = default;

		/// @brief Read only the fixed Header, for fast scans: the counts of the dependencies, not them (see LoadDependencies)
		bool LoadHeader(const Path& path);
		/// @brief The header, then the dependencies filter asks for in one read, nothing else
		/// @param filter Mandatory: the mandatory ones only (the first part), the soft ones left empty. All: both
		bool LoadDependencies(const Path& path, ReferenceFilter filter);
		/// @brief The header, then the data blocks (their table, a stream each): not the dependencies, skipped (see LoadDependencies)
		bool Load(const Path& path);

		/// @brief Write the whole resource: header, dependencies, data block table, data blocks
		bool Save(const Path& path, const Path& tmpDir);

		uint64_t GetType() const;
		void     SetType(uint64_t type);

		uint32_t GetCookerVersion() const;
		void     SetCookerVersion(uint32_t cookerVersion);

		uint64_t GetAssetContentHash() const;
		void     SetAssetContentHash(uint64_t assetContentHash);

		/// @brief From the header (LoadHeader): there without reading the dependencies
		uint32_t GetMandatoryDependencyCount() const;
		uint32_t GetSoftDependencyCount() const;

		/// @brief The resources it needs (the UIDs of their assets), as its cooker found them (see Cooker::AddDependency): read by LoadDependencies, written
		/// by Save. Mandatory: loaded with it. Soft: known (an application build takes them), not loaded with it
		/// @warning The kinds of those of the scenes, prefabs and UI prefabs aren't known (see SceneCooker): all their dependencies are soft, their
		/// mandatory ones included, the set complete. Not to be used as the mandatory ones of these types (a preload would miss them) until the kinds
		/// are found (TODO.txt)
		const Vector<UID>& GetMandatoryDependencies() const;
		const Vector<UID>& GetSoftDependencies() const;
		void               SetDependencies(const Vector<UID>& mandatory, const Vector<UID>& soft);

		const Vector<DataBlockInfo>& GetDataBlocks() const;
		const DataBlockInfo*         FindDataBlock(std::string_view name) const;

		void SetDataBlock(std::string_view name, Stream& stream, bool compressed);
		void RemoveDataBlock(std::string_view name);

	private:
		// Each field at a position multiple of its size, nothing between them: nothing packed, nothing undetermined written
		struct Header
		{
			uint8_t  magic[8] = {};
			uint32_t formatVersion = 0;
			uint32_t cookerVersion = 0;
			uint64_t type = 0;
			uint64_t assetContentHash = 0;
			uint32_t mandatoryDependencyCount = 0;
			uint32_t softDependencyCount = 0;
			uint32_t dataBlockCount = 0;
			uint32_t reserved = 0;
		};
		static_assert(sizeof(Header) == 48);

		struct DataBlockLocation
		{
			uint64_t hashName = 0;
			uint64_t position = 0;
			uint32_t size = 0;
			uint32_t uncompressedSize = 0;
			uint8_t  compressed = 0;
			uint8_t  reserved[7] = {};
		};
		static_assert(sizeof(DataBlockLocation) == 32);

		static constexpr uint32_t DependencySize = 2 * sizeof(uint64_t); // A UID: its low, its high

	private:
		bool ReadHeader(Stream& stream, Header& header);

	private:
		static const uint8_t MAGIC[8];

	private:
		uint64_t _type = 0;
		uint64_t _assetContentHash = 0;
		uint32_t _cookerVersion = 0;

		uint32_t    _mandatoryDependencyCount = 0;
		uint32_t    _softDependencyCount = 0;
		Vector<UID> _mandatoryDependencies;
		Vector<UID> _softDependencies;

		Vector<DataBlockInfo> _dataBlocks;
		Vector<FileStream> _internalDataBlockStream;
		Vector<CompressionStream> _internalCompressionStream;
	};
}
