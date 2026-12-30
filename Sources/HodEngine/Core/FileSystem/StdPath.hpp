#pragma once
#include "HodEngine/Core/FileSystem/Path.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace hod::inline core
{
	/// @brief path for std::filesystem, its text read as UTF-8 (a Path's): never std::filesystem::path(path.GetString().CStr()), whose text of char
	/// Windows reads in its ANSI code page
	inline std::filesystem::path ToStdPath(const Path& path)
	{
		const String& text = path.GetString();
		return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(text.CStr()), text.Length()));
	}

	/// @brief path from std::filesystem, in UTF-8: never path.string(), which Windows gives in its ANSI code page (an exception for a character it
	/// doesn't have)
	inline Path FromStdPath(const std::filesystem::path& path)
	{
		const std::u8string text = path.u8string();
		return Path(String(reinterpret_cast<const char*>(text.data()), static_cast<uint32_t>(text.size())));
	}
}
