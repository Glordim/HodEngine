#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include <pwd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <unistd.h>

#include <fcntl.h>
#include <mach-o/dyld.h>
#include <sys/param.h>

namespace hod::inline core
{
	Path FileSystem::_temporaryPath;
	Path FileSystem::_userSettingsPath;
	Path FileSystem::_executablePath;

	Path FileSystem::GetUserSettingsPath()
	{
		if (FileSystem::_userSettingsPath.Empty() == true)
		{
			struct passwd* pw = getpwuid(getuid());
			FileSystem::_userSettingsPath = pw->pw_dir;
		}
		return FileSystem::_userSettingsPath;
	}

	/// @brief
	/// @return
	Path FileSystem::GetUserHomePath()
	{
		struct passwd* pw = getpwuid(getuid());
		return pw != nullptr ? Path(pw->pw_dir) : Path();
	}

	Path FileSystem::GetExecutablePath()
	{
		if (FileSystem::_executablePath.Empty() == true)
		{
			char     buffer[MAXPATHLEN];
			uint32_t bufferSize = sizeof(buffer);
			if (_NSGetExecutablePath(buffer, &bufferSize) == 0)
			{
				Path path = buffer;

				// When running from an .app bundle, the real executable lives
				// under <bundle>.app/Contents/MacOS/. The rest of the engine
				// expects the executable to sit next to its dylibs/Datas/Templates
				// folders (as it did before bundling), so remap the path to
				// <folder containing the .app>/<executable name>.
				uint32_t bundleMarkerPos = path.GetString().Find(".app/Contents/MacOS/");
				if (bundleMarkerPos != String::Npos)
				{
					Path bundleContainingDir = path.GetString().SubStr(0, bundleMarkerPos);
					path = bundleContainingDir.ParentPath() / path.Filename();
				}

				FileSystem::_executablePath = path;
			}
		}
		return FileSystem::_executablePath;
	}

	bool FileSystem::SetWorkingDirectory(const Path& path)
	{
		if (chdir(path.CStr()) != 0)
		{
			OUTPUT_ERROR("Unable to set working directory");
			return false;
		}
		return true;
	}

	Path FileSystem::GetTemporaryPath()
	{
		if (FileSystem::_temporaryPath.Empty() == true)
		{
			FileSystem::_temporaryPath = "/tmp";
		}
		return FileSystem::_temporaryPath;
	}

	/// @brief
	/// @param path
	/// @return
	FileSystem::Handle FileSystem::Open(const char* path, OpenMode mode)
	{
		int flags = 0;
		switch (mode)
		{
		case OpenMode::Read:
			flags = O_RDONLY;
			break;
		case OpenMode::Write:
			flags = O_WRONLY | O_CREAT | O_TRUNC;
			break;
		case OpenMode::ReadWrite:
			flags = O_RDWR | O_CREAT;
			break;
		}

		FileSystem::Handle handle;
		if (mode == OpenMode::Read)
		{
			handle._fd = open(path, flags);
		}
		else
		{
			handle._fd = open(path, flags, 0644);
		}
		return handle;
	}

	/// @brief
	/// @param handle
	/// @return
	uint32_t FileSystem::GetSize(FileSystem::Handle handle)
	{
		struct stat fileStat;
		if (fstat(handle._fd, &fileStat) == -1)
		{
			return 0;
		}
		return (uint32_t)fileStat.st_size;
	}

	/// @brief
	/// @param handle
	/// @return
	uint32_t FileSystem::GetOffset(FileSystem::Handle handle)
	{
		return (uint32_t)lseek(handle._fd, 0, SEEK_CUR);
	}

	/// @brief
	/// @param handle
	/// @param position
	/// @param mode
	void FileSystem::Seek(FileSystem::Handle handle, uint32_t position, SeekMode mode)
	{
		lseek(handle._fd, position, static_cast<int>(mode));
	}

	/// @brief
	/// @param handle
	/// @param buffer
	/// @param Size
	/// @return
	int32_t FileSystem::Read(FileSystem::Handle handle, void* buffer, uint32_t Size)
	{
		return (int32_t)read(handle._fd, buffer, Size);
	}

	int32_t FileSystem::Write(FileSystem::Handle handle, const void* buffer, uint32_t size)
	{
		return (int32_t)write(handle._fd, buffer, size);
	}

	bool FileSystem::Close(FileSystem::Handle& handle)
	{
		if (close(handle._fd) == 0)
		{
			handle._fd = -1;
			return true;
		}
		return false;
	}

	/// @brief
	/// @return
	bool FileSystem::Handle::IsOpen() const
	{
		return _fd >= 0;
	}

	FileSystem::Handle FileSystem::Handle::Duplicate() const
	{
		Handle duplicate;
		duplicate._path = _path;
		if (IsOpen())
		{
			duplicate._fd = dup(_fd);
		}
		return duplicate;
	}

	bool FileSystem::Exists(const char* path)
	{
		return access(path, F_OK) == 0;
	}

	bool FileSystem::IsDirectory(const char* path)
	{
		struct stat info;
		if (stat(path, &info) != 0)
			return false;

		return S_ISDIR(info.st_mode);
	}

	bool FileSystem::CreateDirectories(const char* path)
	{
		if (path[0] == '\0')
		{
			return false;
		}

		if (IsDirectory(path))
		{
			return true;
		}

		String cleaned = path;
		if (!cleaned.Empty() && cleaned.Back() == '/')
			cleaned.PopBack();

		uint32_t pos = cleaned.FindR('/');
		if (pos != String::Npos)
		{
			String parent = cleaned.SubStr(0, pos);
			if (!parent.Empty() && !CreateDirectories(parent.CStr()))
				return false;
		}

		if (mkdir(cleaned.CStr(), 0755) == 0)
			return true;

		if (errno == EEXIST)
			return true;

		return false;
	}

	bool FileSystem::Remove(const char* path)
	{
		if (path[0] == '\0')
		{
			return false;
		}

		struct stat info;
		if (stat(path, &info) != 0)
			return false;

		if (S_ISDIR(info.st_mode))
		{
			if (rmdir(path) == 0)
				return true;
			return false;
		}
		else
		{
			if (unlink(path) == 0)
				return true;
			return false;
		}
	}

	bool FileSystem::RemoveAll(const char* path)
	{
		if (path[0] == '\0')
		{
			return false;
		}

		// lstat: a symbolic link is removed, never what it leads to
		struct stat info;
		if (lstat(path, &info) != 0)
			return false;

		if (S_ISDIR(info.st_mode))
		{
			DIR* dir = opendir(path);
			if (!dir)
				return false;

			struct dirent* entry;
			while ((entry = readdir(dir)) != nullptr)
			{
				const char* name = entry->d_name;

				if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
				continue;

				std::string childPath = std::string(path) + "/" + name;
				RemoveAll(childPath.c_str());
			}
			closedir(dir);

			if (rmdir(path) != 0)
				return false;

			return true;
		}
		else
		{
			if (unlink(path) != 0)
				return false;
			return true;
		}
	}

	bool FileSystem::CopyFile(const char* pathSrc, const char* pathDst, bool overwrite)
	{
		if (pathSrc[0] == '\0' || pathDst[0] == '\0')
		{
			return false;
		}

		int src = open(pathSrc, O_RDONLY);
		if (src < 0)
			return false;

		struct stat st;
		if (fstat(src, &st) != 0)
		{
			close(src);
			return false;
		}
		if ((st.st_mode & S_IFMT) == S_IFDIR)
		{
			close(src);
			return false;
		}

		int flags = O_WRONLY | O_CREAT;
		if (!overwrite)
			flags |= O_EXCL;

		int dst = open(pathDst, flags, 0644);
		if (dst < 0)
		{
			close(src);
			return false;
		}

		char buffer[4096];
		ssize_t bytes;
		bool ok = true;
		while ((bytes = read(src, buffer, sizeof(buffer))) > 0)
		{
			ssize_t written = write(dst, buffer, bytes);
			if (written != bytes)
			{
				ok = false;
				break;
			}
		}

		if (bytes < 0)
			ok = false;

		close(src);
		close(dst);
		return ok;
	}

	bool FileSystem::IsRegularFile(const char* path)
	{
		if (path[0] == '\0')
		{
			return false;
		}

		struct stat info;
		if (stat(path, &info) != 0)
			return false;

		return S_ISREG(info.st_mode);
	}

	bool FileSystem::Rename(const char* pathSrc, const char* pathDst)
	{
		if (!pathSrc || !pathDst || pathSrc[0] == '\0' || pathDst[0] == '\0')
		{
			return false;
		}

		struct stat info;
		if (stat(pathSrc, &info) != 0)
			return false;

		if (stat(pathDst, &info) == 0)
		{
			if (S_ISDIR(info.st_mode))
			{
				if (rmdir(pathDst) != 0)
					return false;
			}
			else
			{
				if (unlink(pathDst) != 0)
					return false;
			}
		}

		if (rename(pathSrc, pathDst) != 0)
			return false;

		return true;
	}
}
