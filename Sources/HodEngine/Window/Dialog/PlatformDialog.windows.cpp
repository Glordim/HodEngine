#include "HodEngine/Window/Pch.hpp"
#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/StringConversion.hpp>
#include <HodEngine/Window/Dialog/PlatformDialog.hpp>

#include <Windows.h>
#include <shlobj_core.h>

#include <string>

// The W functions only: the engine's texts are UTF-8, the A functions would read and give them in the ANSI code page
namespace hod::inline window
{
	namespace
	{
		std::wstring ToWide(std::string_view text)
		{
			std::wstring wide;
			StringConversion::StringToWString(text, wide);
			return wide;
		}

		Path FromWide(const wchar_t* text)
		{
			return Path::FromNative(text);
		}
	}

	/// @brief
	/// @return
	Path GetOpenFileDialog()
	{
		wchar_t buffer[4096] = {L'\0'};

		OPENFILENAMEW openFileName;
		ZeroMemory(&openFileName, sizeof(openFileName));
		openFileName.lStructSize = sizeof(openFileName);
		openFileName.hwndOwner = NULL;
		openFileName.lpstrFile = buffer;
		openFileName.nMaxFile = static_cast<DWORD>(std::size(buffer));
		openFileName.lpstrFilter = L"Hod Project\0*.hod\0";
		openFileName.nFilterIndex = 1;
		openFileName.lpstrFileTitle = NULL;
		openFileName.nMaxFileTitle = 0;
		openFileName.lpstrInitialDir = NULL;
		openFileName.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

		if (GetOpenFileNameW(&openFileName) == FALSE)
		{
			return Path();
		}
		return FromWide(buffer);
	}

	/// @brief
	/// @return
	Path GetSaveFileDialog(const std::string_view& typeName, const std::string_view& typeExtension, const Path& initialFolder)
	{
		std::wstring fileName = L"EditMe." + ToWide(typeExtension);
		wchar_t      buffer[4096] = {L'\0'};
		fileName.copy(buffer, std::size(buffer) - 1);

		// Its name then its pattern, each ended by a null, the list by another one
		std::wstring filter = ToWide(typeName);
		filter.push_back(L'\0');
		filter += L"*." + ToWide(typeExtension);
		filter.push_back(L'\0');

		const std::wstring initialFolderPath = initialFolder.ToNative();

		OPENFILENAMEW openFileName;
		ZeroMemory(&openFileName, sizeof(openFileName));
		openFileName.lStructSize = sizeof(openFileName);
		openFileName.hwndOwner = NULL;
		openFileName.lpstrFile = buffer;
		openFileName.nMaxFile = static_cast<DWORD>(std::size(buffer));
		openFileName.lpstrFilter = filter.c_str();
		openFileName.nFilterIndex = 1;
		openFileName.lpstrFileTitle = NULL;
		openFileName.nMaxFileTitle = 0;
		openFileName.lpstrInitialDir = initialFolderPath.empty() ? NULL : initialFolderPath.c_str();
		openFileName.Flags = 0; // OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

		if (GetSaveFileNameW(&openFileName) == FALSE)
		{
			return Path();
		}
		return FromWide(buffer);
	}

	/// @brief
	/// @return
	Path GetFolderDialog()
	{
		wchar_t     buffer[MAX_PATH] = {L'\0'};
		BROWSEINFOW browseInfo;
		ZeroMemory(&browseInfo, sizeof(browseInfo));
		browseInfo.hwndOwner = NULL;
		browseInfo.pidlRoot = NULL;
		browseInfo.pszDisplayName = buffer;
		browseInfo.lpszTitle = L"Select a folder";
		browseInfo.ulFlags = BIF_NEWDIALOGSTYLE;
		browseInfo.lpfn = NULL;
		browseInfo.lParam = 0;
		browseInfo.iImage = -1;
		LPITEMIDLIST itemIdLists = SHBrowseForFolderW(&browseInfo);
		if (itemIdLists != NULL)
		{
			wchar_t dirPaths[MAX_PATH] = {L'\0'};
			BOOL    found = SHGetPathFromIDListW(itemIdLists, dirPaths);
			CoTaskMemFree(itemIdLists);
			return found ? FromWide(dirPaths) : Path();
		}

		return Path();
	}

	/// @brief
	/// @param path
	void OpenExplorerAtPath(const Path& path)
	{
		if (FileSystem::GetInstance()->IsDirectory(path))
		{
			ShellExecuteW(NULL, L"open", path.ToNative().c_str(), NULL, NULL, SW_SHOWDEFAULT);
		}
		else if (FileSystem::GetInstance()->IsRegularFile(path))
		{
			const std::wstring param = L"/select,\"" + path.ToNative() + L"\"";
			ShellExecuteW(NULL, L"open", L"explorer.exe", param.c_str(), NULL, SW_SHOWDEFAULT);
		}
		else
		{
			// TODO
		}
	}

	/// @brief
	/// @param title
	/// @param description
	/// @param yesChoice
	/// @param noChoice
	/// @return
	bool ShowYesNoDialog(const std::string_view& title, const std::string_view& description, const std::string_view& /*yesChoice*/,
	                     [[maybe_unused]] const std::string_view& /*noChoice*/)
	{
		return MessageBoxW(NULL, ToWide(description).c_str(), ToWide(title).c_str(), MB_YESNO) == IDYES;
	}
}
