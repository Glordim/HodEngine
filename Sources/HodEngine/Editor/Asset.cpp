#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Editor/Asset.hpp"

#include "HodEngine/Editor/AssetContainer.hpp"
#include "HodEngine/Editor/Thumbnail.hpp"
#include "HodEngine/GameSystems/Resource/ResourceManager.hpp"

#include "HodEngine/RHI/RhiDevice.hpp"
#include "HodEngine/RHI/Texture.hpp"
#include "HodEngine/Renderer/FrameResources.hpp"
#include "HodEngine/Renderer/Renderer.hpp"

namespace hod::inline editor
{
	/// @brief
	Asset::Asset(const Path& path)
	: _path(path)
	{
		_name = _path.Stem().GetString();
		_uid = UID::GenerateUID();
	}

	/// @brief
	Asset::~Asset()
	{
		ReleaseThumbnail();
	}

	/// @brief The thumbnail may already be referenced by this frame's ImGui draw lists (Load() runs from the
	/// AssetDatabase PostRender job, before Renderer::Render()), so its deletion waits for the frame to be done
	void Asset::ReleaseThumbnail() const
	{
		if (_thumbnail != nullptr)
		{
			Renderer* renderer = Renderer::GetInstance();
			if (renderer != nullptr)
			{
				renderer->GetCurrentFrameResources().DeleteAfter(_thumbnail);
			}
			else
			{
				DefaultAllocator::GetInstance().Delete(_thumbnail);
			}
			_thumbnail = nullptr;
		}
		_thumbnailLoaded = false;
	}

	/// @brief
	/// @param path
	void Asset::SetPath(const Path& path)
	{
		std::scoped_lock lock(_mutex);
		_path = path;
		_name = path.Stem().GetString();
	}

	/// @brief
	/// @return
	std::shared_ptr<Asset> Asset::CreateSnapshot() const
	{
		std::scoped_lock       lock(_mutex);
		std::shared_ptr<Asset> snapshot = std::make_shared<Asset>(_path);
		snapshot->_uid = _uid;
		snapshot->_assetType = _assetType;
		snapshot->_subType = _subType;
		snapshot->_contentHash = _contentHash;
		snapshot->_sources = _sources;
		return snapshot;
	}

	/// @brief
	/// @return
	bool Asset::Load()
	{
		AssetContainer assetContainer;
		if (assetContainer.Load(_path) == false)
		{
			if (assetContainer.HasValidHeaderMagic() == true)
			{
				OUTPUT_ERROR("Asset::Load: Unable to load AssetContainer from {}", _path);
			}
			return false;
		}

		const uint64_t previousContentHash = _contentHash;

		{
			std::scoped_lock lock(_mutex);
			_uid = assetContainer.GetUid();
			_assetType = assetContainer.GetAssetType();
			_subType = assetContainer.GetSubType();
			_contentHash = assetContainer.GetContentHash();
			_sources = assetContainer.GetSources();
		}

		ReleaseThumbnail();

		// Saved, imported again, changed by another tool, pulled...: what is loaded of it is outdated
		if (_contentHash != previousContentHash && ResourceManager::GetInstance() != nullptr)
		{
			ResourceManager::GetInstance()->Reload(_uid);
		}

		return true;
	}

	/// @brief
	/// @param instance
	/// @param reflectionDescriptor
	/// @return
	bool Asset::Save(const void* instance, ReflectionDescriptor* reflectionDescriptor)
	{
		(void)instance;
		(void)reflectionDescriptor;
		return false;
	}

	/// @brief
	/// @return
	const UID& Asset::GetUid() const
	{
		return _uid;
	}

	/// @brief
	/// @return
	const Path& Asset::GetPath() const
	{
		return _path;
	}

	/// @brief
	/// @return
	const String& Asset::GetName() const
	{
		return _name;
	}

	/// @brief
	/// @return
	Texture* Asset::GetThumbnail() const
	{
		if (_thumbnailLoaded == false)
		{
			_thumbnailLoaded = true; // Don't retry each frame on assets without thumbnail

			AssetContainer assetContainer;
			if (assetContainer.LoadThumbnail(_path))
			{
				_thumbnail = Thumbnail::CreateTexture(assetContainer.GetThumbnail(), assetContainer.GetThumbnailFilterMode());
			}
		}
		return _thumbnail;
	}
}
