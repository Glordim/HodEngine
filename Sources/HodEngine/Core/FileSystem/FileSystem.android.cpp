#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"

#include <android/asset_manager.h>

namespace hod::inline core
{
	Path FileSystem::_userSettingsPath;
	Path FileSystem::_executablePath;
	Path FileSystem::_temporaryPath;

	Path FileSystem::GetUserSettingsPath()
	{
		return FileSystem::_userSettingsPath;
	}

	Path FileSystem::GetUserHomePath()
	{
		return Path();
	}

	Path FileSystem::GetExecutablePath()
	{
		return FileSystem::_executablePath;
	}

	Path FileSystem::GetTemporaryPath()
	{
		if (FileSystem::_temporaryPath.Empty() == true)
		{
			assert(false); // TODO
		}
		return FileSystem::_temporaryPath;
	}

	bool FileSystem::SetWorkingDirectory(const Path& path)
	{
		return false;
	}

	bool FileSystem::Init(AAssetManager* assetManager)
	{
		_assetManager = assetManager;
		return true;
	}

	FileSystem::Handle FileSystem::Open(const char* path, OpenMode mode)
	{
		FileSystem::Handle handle;
		if (mode != OpenMode::Read)
		{
			return handle;
		}
		handle._asset = AAssetManager_open(_assetManager, path, AASSET_MODE_BUFFER);
		return handle;
	}

	uint32_t FileSystem::GetSize(FileSystem::Handle handle)
	{
		return (uint32_t)AAsset_getLength(handle._asset);
	}

	uint32_t FileSystem::GetOffset(FileSystem::Handle handle)
	{
		return (uint32_t)AAsset_seek(handle._asset, 0, static_cast<int>(SeekMode::Current));
	}

	void FileSystem::Seek(FileSystem::Handle handle, uint32_t position, SeekMode mode)
	{
		AAsset_seek(handle._asset, position, static_cast<int>(mode));
	}

	int32_t FileSystem::Read(FileSystem::Handle handle, void* buffer, uint32_t Size)
	{
		return AAsset_read(handle._asset, buffer, Size);
	}

	int32_t FileSystem::Write(FileSystem::Handle handle, const void* buffer, uint32_t size)
	{
		(void)handle;
		(void)buffer;
		(void)size;
		return -1;
	}

	bool FileSystem::Close(FileSystem::Handle& handle)
	{
		AAsset_close(handle._asset);
		handle._asset = nullptr;
		return true;
	}

	bool FileSystem::Handle::IsOpen() const
	{
		return _asset != nullptr;
	}

	FileSystem::Handle FileSystem::Handle::Duplicate() const
	{
		Handle duplicate;
		duplicate._path = _path;
		// AAsset does not support duplication
		return duplicate;
	}

	/// @brief A file of the APK's assets, the only ones read on Android (a folder isn't one: false)
	/// @param path
	/// @return
	bool FileSystem::Exists(const char* path)
	{
		return IsRegularFile(path);
	}

	bool FileSystem::IsDirectory(const char* /*path*/)
	{
		return false;
	}

	bool FileSystem::CreateDirectories(const char* /*path*/)
	{
		return false;
	}

	bool FileSystem::Remove(const char* /*path*/)
	{
		return false;
	}

	bool FileSystem::RemoveAll(const char* /*path*/)
	{
		return false;
	}

	bool FileSystem::CopyFile(const char* /*pathSrc*/, const char* /*pathDst*/, bool /*overwrite*/)
	{
		return false;
	}

	/// @brief
	/// @param path
	/// @return
	bool FileSystem::IsRegularFile(const char* path)
	{
		AAsset* asset = AAssetManager_open(_assetManager, path, AASSET_MODE_UNKNOWN);
		if (asset == nullptr)
		{
			return false;
		}
		AAsset_close(asset);
		return true;
	}

	bool FileSystem::Rename(const char* /*pathSrc*/, const char* /*pathDst*/)
	{
		return false;
	}
}
