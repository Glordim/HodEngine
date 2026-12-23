#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"
#include "HodEngine/Core/DynamicLibrary/DynamicLibrary.hpp"

#include "HodEngine/Core/Output/OutputService.hpp"

#undef CopyFile

namespace hod::inline core
{
	/// @brief
	/// @param path
	/// @return
	Path DynamicLibrary::GetFilePath(const Path& path)
	{
		Path filePath = path;
		if (filePath.HasExtension() == false)
		{
			filePath += GetModuleExtension();
		}
		else
		{
			filePath.ReplaceExtension(GetModuleExtension());
		}
		filePath.ReplaceFilename(GetModulePrefix() + filePath.Filename().GetString());
		return filePath;
	}

	/// @brief
	/// @param path
	/// @param copyForSupportReload
	void DynamicLibrary::Init(const Path& path, bool copyForSupportReload)
	{
		_path = GetFilePath(path);
		_copyForSupportReload = copyForSupportReload;

		_copyPath = _path;
		if (_copyForSupportReload == true)
		{
			// Its name kept: a library linking it, loaded the same way, finds it loaded already instead of loading the file (which it would lock)
			_copyPath = _path.ParentPath() / "Loaded" / _path.Filename();
		}
	}

	/// @brief
	DynamicLibrary::~DynamicLibrary()
	{
		Unload();
	}

	/// @brief
	/// @return
	const Path& DynamicLibrary::GetPath() const
	{
		return _path;
	}

	/// @brief
	/// @return
	bool DynamicLibrary::Load()
	{
		if (_copyForSupportReload == true)
		{
			try
			{
				FileSystem::GetInstance()->CreateDirectories(_copyPath.ParentPath());
				FileSystem::GetInstance()->CopyFile(_path, _copyPath, true);
			}
			catch (std::exception& e)
			{
				OUTPUT_ERROR("DynamicLibrary::Load(): {}", e.what());
			}
			return InternalLoad(_copyPath);
		}
		else
		{
			return InternalLoad(_path);
		}
	}

	/// @brief
	/// @return
	bool DynamicLibrary::Unload()
	{
		if (InternalUnload() == false)
		{
			return false;
		}

		if (_copyForSupportReload == true && FileSystem::GetInstance()->Exists(_copyPath))
		{
			try
			{
				FileSystem::GetInstance()->Remove(_copyPath);
			}
			catch (...)
			{
			}
		}

		return true;
	}

	/// @brief
	/// @return
	bool DynamicLibrary::Reload()
	{
		if (Unload() == false)
		{
			return false;
		}
		if (Load() == false)
		{
			return false;
		}
		return true;
	}
}
