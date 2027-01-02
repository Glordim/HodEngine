#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/OS.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/StringConversion.hpp"

#include <string>
#include <string_view>
#include <win32/io.h>
#include <win32/misc.h>
#include <win32/window.h>

#include <HodEngine/Core/FileSystem/Path.hpp>

//#include <windows.h>

extern "C"
{
	HINSTANCE ShellExecuteW(_In_opt_ HWND hwnd, _In_opt_ LPCWSTR lpOperation, _In_ LPCWSTR lpFile, _In_opt_ LPCWSTR lpParameters, _In_opt_ LPCWSTR lpDirectory, _In_ INT nShowCmd);
	LPWSTR*   CommandLineToArgvW(_In_ LPCWSTR lpCmdLine, _Out_ int* pNumArgs);
	HANDLE    LocalFree(HANDLE hMem);

	BOOL      IsClipboardFormatAvailable(_In_ UINT format);
	BOOL      OpenClipboard(_In_opt_ HWND hWndNewOwner);
	HANDLE    GetClipboardData(_In_ UINT uFormat);
	HANDLE    SetClipboardData(_In_ UINT uFormat, _In_opt_ HANDLE hMem);
	BOOL      EmptyClipboard(VOID);
	BOOL      CloseClipboard(VOID);

	#define CF_UNICODETEXT 13

	HGLOBAL   GlobalAlloc(_In_ UINT uFlags, _In_ SIZE_T dwBytes);
	LPVOID    GlobalLock(_In_ HGLOBAL hMem);
	BOOL      GlobalUnlock(_In_ HGLOBAL hMem);
	HGLOBAL   GlobalFree(HGLOBAL hMem);

	#define GMEM_MOVEABLE       0x0002
}

namespace hod::inline core
{
	/// @brief
	/// @return
	String OS::GetLastWin32ErrorMessage()
	{
		LPWSTR buffer = nullptr;
		DWORD  dw = GetLastError();

		DWORD length = ::FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, dw,
		                                MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), reinterpret_cast<LPWSTR>(&buffer), 0, NULL);

		String message;
		if (buffer != nullptr)
		{
			while (length > 0 && (buffer[length - 1] == L'\r' || buffer[length - 1] == L'\n' || buffer[length - 1] == L' '))
			{
				--length; // Its end of line: the message goes in a sentence
			}
			buffer[length] = L'\0';
			StringConversion::WStringToString(buffer, message);
			::LocalFree(buffer);
		}

		return message;
	}

	/// @brief
	/// @param filePath
	bool OS::OpenFileWithDefaultApp(const char* filePath)
	{
		std::wstring widePath;
		StringConversion::StringToWString(std::string_view(filePath), widePath);
		HINSTANCE result = ShellExecuteW(NULL, L"open", widePath.c_str(), NULL, NULL, SW_SHOWNORMAL);
		if ((INT_PTR)result <= 32)
		{
			OUTPUT_ERROR("OS::OpenFileWithDefaultApp: ShellExecute open {} fail ({})", filePath, OS::GetLastWin32ErrorMessage());
			return false;
		}
		return true;
	}

	bool OS::SetEnv(const char* name, const char* value)
	{
		std::wstring wideName;
		std::wstring wideValue;
		StringConversion::StringToWString(std::string_view(name), wideName);
		StringConversion::StringToWString(std::string_view(value), wideValue);
		if (SetEnvironmentVariableW(wideName.c_str(), wideValue.c_str()) == FALSE)
		{
			OUTPUT_ERROR("OS::SetEnv: SetEnvironmentVariable set {}={} fail ({})", name, value, OS::GetLastWin32ErrorMessage());
			return false;
		}
		return true;
	}

	/// @brief
	/// @param name
	/// @return
	String OS::GetEnv(const char* name)
	{
		std::wstring wideName;
		StringConversion::StringToWString(std::string_view(name), wideName);

		std::wstring wideValue;
		DWORD        size = GetEnvironmentVariableW(wideName.c_str(), nullptr, 0); // Its end included
		while (size > wideValue.size()) // Again if it was changed meanwhile, longer
		{
			wideValue.resize(size);
			size = GetEnvironmentVariableW(wideName.c_str(), wideValue.data(), static_cast<DWORD>(wideValue.size())); // Its end not included
		}
		wideValue.resize(size);

		String value;
		StringConversion::WStringToString(wideValue, value);
		return value;
	}

	bool OS::ReadClipboard(String& value)
	{
		if (IsClipboardFormatAvailable(CF_UNICODETEXT) == FALSE || OpenClipboard(NULL) == FALSE)
			return false;

		bool success = false;
		HGLOBAL hGlobal = GetClipboardData(CF_UNICODETEXT);
		if (hGlobal != NULL)
		{
			const wchar_t* lpWStr = static_cast<const wchar_t*>(GlobalLock(hGlobal));
			if (lpWStr != NULL)
			{
				size_t len = std::char_traits<wchar_t>::length(lpWStr);
				size_t sizeNeeded = StringConversion::WStringToStringSize(lpWStr, len);
				if (sizeNeeded > 0)
				{
					value.Resize(sizeNeeded);
					success = StringConversion::WStringToString(lpWStr, len, value.Data(), sizeNeeded);
				}
				GlobalUnlock(hGlobal);
			}
		}
		CloseClipboard();
		return success;
	}

	bool OS::WriteClipboard(const std::string_view& value)
	{
		if (OpenClipboard(NULL) == FALSE)
			return false;

		bool success = false;
		size_t wLen = StringConversion::StringToWStringSize(value);
		HGLOBAL hGlobal = GlobalAlloc(GMEM_MOVEABLE, (wLen + 1) * sizeof(wchar_t));
		if (hGlobal != NULL)
		{
			wchar_t* lpStr = static_cast<wchar_t*>(GlobalLock(hGlobal));
			if (lpStr != NULL)
			{
				StringConversion::StringToWString(value, lpStr, wLen);
				lpStr[wLen] = L'\0';
				GlobalUnlock(hGlobal);
			}

			EmptyClipboard();
			success = SetClipboardData(CF_UNICODETEXT, hGlobal) != NULL;

			GlobalFree(hGlobal);
		}

		CloseClipboard();
		return success;
	}

	/// @brief
	/// @param argc
	/// @param argv
	/// @return
	Vector<String> OS::GetLaunchArguments(int argc, char** argv)
	{
		// Split as the C runtime splits it for argv (what Process::Run quotes for)
		Vector<String> arguments;
		int            count = 0;
		LPWSTR*        wideArguments = CommandLineToArgvW(GetCommandLineW(), &count);
		if (wideArguments != nullptr)
		{
			for (int index = 0; index < count; ++index)
			{
				String argument;
				StringConversion::WStringToString(wideArguments[index], argument);
				arguments.PushBack(std::move(argument));
			}
			LocalFree(wideArguments);
			return arguments;
		}

		for (int index = 0; index < argc; ++index)
		{
			arguments.PushBack(argv[index]); // Not read again: as given
		}
		return arguments;
	}
}
