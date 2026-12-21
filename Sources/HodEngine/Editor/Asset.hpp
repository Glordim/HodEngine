#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <cstdint>
#include <stdint.h>

#include <HodEngine/Core/FileSystem/Path.hpp>

#include "HodEngine/Core/Reflection/ReflectionMacros.hpp"
#include "HodEngine/Editor/AssetContainer.hpp"
#include "HodEngine/Editor/Importer/Importer.hpp"
#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/UID.hpp>

#include <memory>
#include <mutex>

namespace hod::inline rhi
{
	class Texture;
}

namespace hod::inline editor
{
	/// @brief
	class HOD_EDITOR_API Asset : public std::enable_shared_from_this<Asset>
	{
	public:
		Asset(const Path& path);
		~Asset();

		bool Load();
		bool Save(const void* instance, ReflectionDescriptor* reflectionDescriptor);

		const UID&    GetUid() const;
		const Path&   GetPath() const;
		const String& GetName() const;

		uint64_t GetType() const { return _assetType; }
		uint64_t GetSubType() const { return _subType; }
		uint64_t GetContentHash() const { return _contentHash; }

		bool HasSources() const { return _sources.Empty() == false; }
		const Vector<AssetContainer::SourceInfo>& GetSources() const { return _sources; }

		Texture* GetThumbnail() const;

		void SetPath(const Path& path);

		/// @brief A copy of what is known of it now (not its thumbnail), for another thread: the asset itself changes on its own one (reloaded, renamed)
		std::shared_ptr<Asset> CreateSnapshot() const;

	private:
		void ReleaseThumbnail() const;

	private:
		String _name;
		Path _path;
		UID _uid;
		uint64_t _assetType = 0;
		uint64_t _subType = 0;
		uint64_t _contentHash = 0;
		Vector<AssetContainer::SourceInfo> _sources;

		mutable std::mutex _mutex; // Held to change the members above, and to read them from another thread (CreateSnapshot)

		// Lazily created on the first GetThumbnail() (only for assets actually displayed), reset by Load()
		mutable Texture* _thumbnail = nullptr;
		mutable bool     _thumbnailLoaded = false;
	};
}
