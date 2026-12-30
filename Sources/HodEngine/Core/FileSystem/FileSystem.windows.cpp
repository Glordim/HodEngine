#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/FileSystem/FileSystem.hpp"
#include "HodEngine/Core/OS.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/StringConversion.hpp"

#include <shlobj.h>
#include <win32/file.h>

#include <cwchar>
#include <string>

extern "C"
{
	// DWORD WINAPI GetFileSize(_In_ HANDLE hFile, _Out_opt_ LPDWORD lpFileSizeHigh);
}

#undef CopyFile

namespace hod::inline core
{
	static_assert(static_cast<DWORD>(FileSystem::SeekMode::Begin) == FILE_BEGIN);
	static_assert(static_cast<DWORD>(FileSystem::SeekMode::Current) == FILE_CURRENT);
	static_assert(static_cast<DWORD>(FileSystem::SeekMode::End) == FILE_END);

	// The W functions only: a path is UTF-8 (a Path's text), the A functions would read it in the ANSI code page
	namespace
	{
		/// @brief path as the W functions take it
		std::wstring ToWide(const char* path)
		{
			std::wstring wide;
			StringConversion::StringToWString(std::string_view(path), wide);
			return wide;
		}

		/// @brief What path is removed, a folder with what it holds; a link (a junction, a symbolic link) removed, never what it leads to
		bool RemoveAllNative(const std::wstring& path)
		{
			DWORD attr = GetFileAttributesW(path.c_str());
			if (attr == INVALID_FILE_ATTRIBUTES)
			{
				return false;
			}

			if ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0)
			{
				return DeleteFileW(path.c_str()) != FALSE;
			}

			if ((attr & FILE_ATTRIBUTE_REPARSE_POINT) == 0)
			{
				std::wstring prefix = path;
				if (prefix.back() != L'\\' && prefix.back() != L'/')
				{
					prefix += L'\\';
				}
				const std::wstring searchPath = prefix + L'*';

				WIN32_FIND_DATAW findData;
				HANDLE           hFind = FindFirstFileW(searchPath.c_str(), &findData);
				if (hFind != INVALID_HANDLE_VALUE)
				{
					do
					{
						if (std::wcscmp(findData.cFileName, L".") == 0 || std::wcscmp(findData.cFileName, L"..") == 0)
						{
							continue;
						}
						RemoveAllNative(prefix + findData.cFileName);
					} while (FindNextFileW(hFind, &findData));

					FindClose(hFind);
				}
			}
			return RemoveDirectoryW(path.c_str()) != FALSE;
		}
	}

	Path FileSystem::_temporaryPath;
	Path FileSystem::_userSettingsPath;
	Path FileSystem::_executablePath;

	Path FileSystem::GetUserSettingsPath()
	{
		if (FileSystem::_userSettingsPath.Empty() == true)
		{
			PWSTR wpath = nullptr;

			[[maybe_unused]] HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, NULL, &wpath);

			assert(SUCCEEDED(hr) && wpath != nullptr);

			FileSystem::_userSettingsPath = Path::FromNative(wpath);
			CoTaskMemFree(wpath);
		}
		return FileSystem::_userSettingsPath;
	}

	/// @brief
	/// @return
	Path FileSystem::GetUserHomePath()
	{
		PWSTR wpath = nullptr;
		Path  path;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, NULL, &wpath)) && wpath != nullptr)
		{
			path = Path::FromNative(wpath);
		}
		CoTaskMemFree(wpath);
		return path;
	}

	Path FileSystem::GetExecutablePath()
	{
		if (FileSystem::_executablePath.Empty() == true)
		{
			// Cut to the buffer's size: a longer one until it fits
			std::wstring executablePath(MAX_PATH, L'\0');
			while (executablePath.size() <= 32768)
			{
				DWORD length = GetModuleFileNameW(nullptr, executablePath.data(), static_cast<DWORD>(executablePath.size()));
				if (length == 0)
				{
					break;
				}
				if (length < executablePath.size())
				{
					executablePath.resize(length);
					FileSystem::_executablePath = Path::FromNative(executablePath.c_str());
					break;
				}
				executablePath.resize(executablePath.size() * 2);
			}
		}
		return FileSystem::_executablePath;
	}

	Path FileSystem::GetTemporaryPath()
	{
		if (FileSystem::_temporaryPath.Empty() == true)
		{
			wchar_t tempPath[MAX_PATH];
			if (GetTempPathW(MAX_PATH, tempPath) != 0)
			{
				FileSystem::_temporaryPath = Path::FromNative(tempPath);
			}
		}
		return FileSystem::_temporaryPath;
	}

	bool FileSystem::SetWorkingDirectory(const Path& path)
	{
		if (SetCurrentDirectoryW(path.ToNative().c_str()) == FALSE)
		{
			OUTPUT_ERROR("Unable to set working directory");
			return false;
		}
		return true;
	}

	/// @brief
	/// @param path
	/// @return
	FileSystem::Handle FileSystem::Open(const char* path, OpenMode mode)
	{
		DWORD access = 0;
		DWORD shareMode = 0;
		DWORD creation = 0;

		switch (mode)
		{
		case OpenMode::Read:
			access = GENERIC_READ;
			shareMode = FILE_SHARE_READ;
			creation = OPEN_EXISTING;
			break;
		case OpenMode::Write:
			access = GENERIC_WRITE;
			shareMode = 0;
			creation = CREATE_ALWAYS;
			break;
		case OpenMode::ReadWrite:
			access = GENERIC_READ | GENERIC_WRITE;
			shareMode = 0;
			creation = OPEN_ALWAYS;
			break;
		}

		FileSystem::Handle handle;
		handle._handle = CreateFileW(ToWide(path).c_str(), access, shareMode, NULL, creation, FILE_ATTRIBUTE_NORMAL, NULL);
		if (handle._handle == INVALID_HANDLE_VALUE)
		{
			OUTPUT_ERROR("Unable to open file at : {}, {}", path, OS::GetLastWin32ErrorMessage());
		}
		return handle;
	}

	/// @brief
	/// @param handle
	/// @return
	uint32_t FileSystem::GetSize(FileSystem::Handle handle)
	{
		return GetFileSize(handle._handle, NULL);
	}

	/// @brief
	/// @param handle
	/// @return
	uint32_t FileSystem::GetOffset(FileSystem::Handle handle)
	{
		return SetFilePointer(handle._handle, 0, NULL, FILE_CURRENT);
	}

	/// @brief
	/// @param handle
	/// @param position
	/// @param mode
	void FileSystem::Seek(FileSystem::Handle handle, uint32_t position, SeekMode mode)
	{
		SetFilePointer(handle._handle, position, NULL, static_cast<DWORD>(mode));
	}

	/// @brief
	/// @param handle
	/// @param buffer
	/// @param Size
	/// @return
	int32_t FileSystem::Read(FileSystem::Handle handle, void* buffer, uint32_t Size)
	{
		DWORD readedBytes = 0;
		if (ReadFile(handle._handle, buffer, Size, &readedBytes, NULL) == TRUE)
		{
			return (int32_t)readedBytes;
		}
		return -1;
	}

	int32_t FileSystem::Write(FileSystem::Handle handle, const void* buffer, uint32_t size)
	{
		DWORD writtenBytes = 0;
		if (WriteFile(handle._handle, buffer, size, &writtenBytes, NULL) == TRUE)
		{
			return (int32_t)writtenBytes;
		}
		return -1;
	}

	bool FileSystem::Close(FileSystem::Handle& handle)
	{
		if (CloseHandle(handle._handle) == TRUE)
		{
			handle._handle = INVALID_HANDLE_VALUE;
			return true;
		}
		return false;
	}

	/// @brief
	/// @return
	bool FileSystem::Handle::IsOpen() const
	{
		return _handle != INVALID_HANDLE_VALUE;
	}

	FileSystem::Handle FileSystem::Handle::Duplicate() const
	{
		Handle duplicate;
		duplicate._path = _path;
		if (IsOpen())
		{
			::DuplicateHandle(GetCurrentProcess(), _handle, GetCurrentProcess(), &duplicate._handle, 0, FALSE, DUPLICATE_SAME_ACCESS);
		}
		return duplicate;
	}

	bool FileSystem::Exists(const char* path)
	{
		DWORD attr = GetFileAttributesW(ToWide(path).c_str());
		return attr != INVALID_FILE_ATTRIBUTES;
	}

	bool FileSystem::IsDirectory(const char* path)
	{
		DWORD attr = GetFileAttributesW(ToWide(path).c_str());
		if (attr == INVALID_FILE_ATTRIBUTES)
		{
			return false;
		}
		return (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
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
		if (cleaned.Back() == '\\' || cleaned.Back() == '/')
		{
			cleaned.PopBack();
		}

		size_t pos = cleaned.FindLastOf("\\/");

		if (pos != String::Npos)
		{
			String parent = cleaned.SubStr(0, pos);
			if (!parent.Empty() && !CreateDirectories(parent))
			{
				return false;
			}
		}

		if (CreateDirectoryW(ToWide(cleaned.CStr()).c_str(), nullptr))
		{
			return true;
		}

		DWORD err = GetLastError();
		if (err == ERROR_ALREADY_EXISTS)
		{
			return true;
		}

		return false;
	}

	bool FileSystem::Remove(const char* path)
	{
		if (path[0] == '\0')
		{
			return false;
		}

		const std::wstring widePath = ToWide(path);
		DWORD              attr = GetFileAttributesW(widePath.c_str());
		if (attr == INVALID_FILE_ATTRIBUTES)
		{
			return false;
		}

		if (attr & FILE_ATTRIBUTE_DIRECTORY)
		{
			return RemoveDirectoryW(widePath.c_str()) != FALSE;
		}
		return DeleteFileW(widePath.c_str()) != FALSE;
	}

	bool FileSystem::RemoveAll(const char* path)
	{
		if (path[0] == '\0')
		{
			return false;
		}
		return RemoveAllNative(ToWide(path));
	}

	bool FileSystem::CopyFile(const char* pathSrc, const char* pathDst, bool overwrite)
	{
		if (pathSrc[0] == '\0' || pathDst[0] == '\0')
		{
			return false;
		}

		const std::wstring widePathSrc = ToWide(pathSrc);
		DWORD              srcAttr = GetFileAttributesW(widePathSrc.c_str());
		if (srcAttr == INVALID_FILE_ATTRIBUTES)
		{
			return false;
		}

		if (srcAttr & FILE_ATTRIBUTE_DIRECTORY)
		{
			return false;
		}

		BOOL ok = CopyFileW(widePathSrc.c_str(), ToWide(pathDst).c_str(), overwrite ? FALSE : TRUE);
		return ok != 0;
	}

	bool FileSystem::IsRegularFile(const char* path)
	{
		if (path[0] == '\0')
		{
			return false;
		}

		DWORD attr = GetFileAttributesW(ToWide(path).c_str());
		if (attr == INVALID_FILE_ATTRIBUTES)
		{
			return false;
		}

		if ((attr & FILE_ATTRIBUTE_DIRECTORY) != 0 || (attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
		{
			return false;
		}

		return true;
	}

	bool FileSystem::Rename(const char* pathSrc, const char* pathDst)
	{
		if (!pathSrc || !pathDst || pathSrc[0] == '\0' || pathDst[0] == '\0')
		{
			return false;
		}

		const std::wstring widePathSrc = ToWide(pathSrc);
		DWORD              attr = GetFileAttributesW(widePathSrc.c_str());
		if (attr == INVALID_FILE_ATTRIBUTES)
		{
			return false;
		}

		BOOL ok = MoveFileExW(widePathSrc.c_str(), ToWide(pathDst).c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING);

		return ok != 0;
	}
}
