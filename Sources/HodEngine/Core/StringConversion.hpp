#pragma once
#include "HodEngine/Core/Export.hpp"

#include "HodEngine/Core/String.hpp"
#include "HodEngine/Core/StringView.hpp"
#include <cstdint>
#include <string_view>

namespace hod::inline core
{
	namespace StringConversion
	{
		/// @brief UTF-16 read one code unit at a time, as a typed text arrives (Win32's WM_CHAR, macOS' unichar): a pair of surrogates gives one code point
		class HOD_CORE_API Utf16Decoder
		{
		public:
			/// @return true with codePoint once unit ends a character; false for the first half of a pair (kept for the next unit) and for a half
			/// alone (dropped: a second half without its first, a first half followed by anything but its second)
			bool Decode(uint16_t unit, uint32_t& codePoint);

		private:
			uint16_t _highSurrogate = 0; // The first half of a pair, waiting for its second
		};

		/// @brief An integer that is the whole text, by std::from_chars' rules: no white space, no '+', a '-' for a signed type only, no prefix
		/// ("0x": the caller's), leading zeros accepted. False otherwise (empty, another character, too large for its type), out left as it was
		/// @param base 2 to 36, the letters past 9 in either case; false otherwise
		[[nodiscard]] HOD_CORE_API bool ParseInt(StringView text, int8_t& out, int base = 10);
		[[nodiscard]] HOD_CORE_API bool ParseInt(StringView text, uint8_t& out, int base = 10);
		[[nodiscard]] HOD_CORE_API bool ParseInt(StringView text, int16_t& out, int base = 10);
		[[nodiscard]] HOD_CORE_API bool ParseInt(StringView text, uint16_t& out, int base = 10);
		[[nodiscard]] HOD_CORE_API bool ParseInt(StringView text, int32_t& out, int base = 10);
		[[nodiscard]] HOD_CORE_API bool ParseInt(StringView text, uint32_t& out, int base = 10);
		[[nodiscard]] HOD_CORE_API bool ParseInt(StringView text, int64_t& out, int base = 10);
		[[nodiscard]] HOD_CORE_API bool ParseInt(StringView text, uint64_t& out, int base = 10);

		/// @brief A floating point number that is the whole text, by std::from_chars' rules (no white space, no '+', no hexadecimal): decimal
		/// or scientific ("1", "-0.5", ".5", "1.5e-3"), "inf", "infinity" or "nan" in either case. Too large an infinity (1e999: how DocumentWriterJson
		/// writes one), too small 0. False otherwise, out left as it was. Its decimal point is the C locale's, '.' while nothing calls setlocale
		/// (read by strtod: libc++ has no floating point std::from_chars)
		[[nodiscard]] HOD_CORE_API bool ParseFloat(StringView text, float& out);
		[[nodiscard]] HOD_CORE_API bool ParseFloat(StringView text, double& out);

#if defined(PLATFORM_WINDOWS)
		HOD_CORE_API bool   StringToWString(const std::string_view& str, std::wstring& result);
		HOD_CORE_API size_t StringToWStringSize(const std::string_view& str);
		HOD_CORE_API bool   StringToWString(const std::string_view& str, wchar_t* buffer, size_t bufferSize);

		HOD_CORE_API bool   WStringToString(const std::wstring& str, String& result);
		HOD_CORE_API bool   WStringToString(const wchar_t* str, String& result);
		HOD_CORE_API size_t WStringToStringSize(const wchar_t* str, size_t len);
		HOD_CORE_API bool   WStringToString(const wchar_t* str, size_t len, char* buffer, size_t bufferSize);
#endif

		template<typename... Args>
		String StringFormat(const std::string_view& format, Args... args)
		{
			int size = std::snprintf(nullptr, 0, format.data(), args...) + 1; // Extra space for '\0'
			if (size <= 0)
			{
				return String();
			}

			char buffer[4096] = {'\0'};

			String result;
			result.Reserve(size);
			std::snprintf(buffer, size, format.data(), args...);
			buffer[size - 1] = '\0';
			result = buffer;
			return result;
		}
	}
}
