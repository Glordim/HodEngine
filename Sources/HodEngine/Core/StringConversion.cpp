#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/StringConversion.hpp"

#include <charconv>
#include <cstdlib>
#include <cstring>
#include <type_traits>

#if defined(PLATFORM_WINDOWS)
	#include <win32/misc.h> // WideCharToMultiByte
#endif

namespace hod::inline core
{
	namespace StringConversion
	{
		namespace
		{
			template<typename _Integer_>
			bool ParseInteger(StringView text, _Integer_& out, int base)
			{
				if (base < 2 || base > 36)
				{
					return false;
				}
				const char*            end = text.Data() + text.Size();
				_Integer_              value = 0;
				std::from_chars_result result = std::from_chars(text.Data(), end, value, base);
				if (result.ec != std::errc() || result.ptr != end)
				{
					return false;
				}
				out = value;
				return true;
			}

			/// @brief strtod (strtof) reads to a null and more than std::from_chars: what from_chars refuses refused first (white space, '+',
			/// hexadecimal), the text given as a copy ended by a null
			template<typename _Float_>
			bool ParseFloatingPoint(StringView text, _Float_& out)
			{
				const uint32_t size = text.Size();
				const uint32_t first = (size > 0 && text[0] == '-') ? 1 : 0;
				if (first == size)
				{
					return false;
				}
				const char character = text[first];
				const bool startsAsNumber =
					(character >= '0' && character <= '9') || character == '.' || character == 'i' || character == 'I' || character == 'n' || character == 'N';
				const bool hexadecimal = character == '0' && first + 1 < size && (text[first + 1] == 'x' || text[first + 1] == 'X');
				if (startsAsNumber == false || hexadecimal)
				{
					return false;
				}

				char        buffer[64];
				String      longCopy; // Longer than the shortest form of any double: written by hand
				const char* copy = buffer;
				if (size < sizeof(buffer))
				{
					std::memcpy(buffer, text.Data(), size);
					buffer[size] = '\0';
				}
				else
				{
					longCopy.Assign(text.Data(), size);
					copy = longCopy.CStr();
				}

				char*   end = nullptr;
				_Float_ value;
				if constexpr (std::is_same_v<_Float_, float>)
				{
					value = std::strtof(copy, &end);
				}
				else
				{
					value = std::strtod(copy, &end);
				}
				if (end != copy + size) // A null in the text stops it too
				{
					return false;
				}
				out = value;
				return true;
			}
		}

		bool ParseInt(StringView text, int8_t& out, int base)
		{
			return ParseInteger(text, out, base);
		}

		bool ParseInt(StringView text, uint8_t& out, int base)
		{
			return ParseInteger(text, out, base);
		}

		bool ParseInt(StringView text, int16_t& out, int base)
		{
			return ParseInteger(text, out, base);
		}

		bool ParseInt(StringView text, uint16_t& out, int base)
		{
			return ParseInteger(text, out, base);
		}

		bool ParseInt(StringView text, int32_t& out, int base)
		{
			return ParseInteger(text, out, base);
		}

		bool ParseInt(StringView text, uint32_t& out, int base)
		{
			return ParseInteger(text, out, base);
		}

		bool ParseInt(StringView text, int64_t& out, int base)
		{
			return ParseInteger(text, out, base);
		}

		bool ParseInt(StringView text, uint64_t& out, int base)
		{
			return ParseInteger(text, out, base);
		}

		bool ParseFloat(StringView text, float& out)
		{
			return ParseFloatingPoint(text, out);
		}

		bool ParseFloat(StringView text, double& out)
		{
			return ParseFloatingPoint(text, out);
		}

		/// @brief
		/// @param unit
		/// @param codePoint
		/// @return
		bool Utf16Decoder::Decode(uint16_t unit, uint32_t& codePoint)
		{
			if (unit >= 0xD800 && unit <= 0xDBFF) // A first half
			{
				_highSurrogate = unit;
				return false;
			}
			if (unit >= 0xDC00 && unit <= 0xDFFF) // A second half
			{
				const uint16_t highSurrogate = _highSurrogate;
				_highSurrogate = 0;
				if (highSurrogate == 0)
				{
					return false;
				}
				codePoint = 0x10000 + ((static_cast<uint32_t>(highSurrogate) - 0xD800) << 10) + (static_cast<uint32_t>(unit) - 0xDC00);
				return true;
			}
			_highSurrogate = 0;
			codePoint = unit;
			return true;
		}

#if defined(PLATFORM_WINDOWS)
		/// @brief
		/// @param str
		/// @param result
		/// @return
		bool StringToWString(const std::string_view& str, std::wstring& result)
		{
			size_t sizeNeeded = StringToWStringSize(str);
			if (sizeNeeded == 0)
			{
				result.clear();
				return str.empty();
			}
			result.resize(sizeNeeded, L'\0');
			return StringToWString(str, &result[0], sizeNeeded);
		}

		/// @brief
		/// @param str
		/// @param result
		/// @return
		bool WStringToString(const std::wstring& str, String& result)
		{
			if (str.empty())
			{
				result.Clear(); // Empty, not what it held
				return true;
			}
			size_t sizeNeeded = WStringToStringSize(str.c_str(), str.size());
			if (sizeNeeded == 0)
				return false;
			result.Resize(sizeNeeded);
			return WStringToString(str.c_str(), str.size(), result.Data(), sizeNeeded);
		}

		bool WStringToString(const wchar_t* str, String& result)
		{
			if (str == nullptr || str[0] == L'\0')
			{
				result.Clear();
				return str != nullptr;
			}
			size_t len = std::char_traits<wchar_t>::length(str);
			size_t sizeNeeded = WStringToStringSize(str, len);
			if (sizeNeeded == 0)
				return false;
			result.Resize(sizeNeeded);
			return WStringToString(str, len, result.Data(), sizeNeeded);
		}

		size_t StringToWStringSize(const std::string_view& str)
		{
			int size = MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
			return size > 0 ? static_cast<size_t>(size) : 0;
		}

		bool StringToWString(const std::string_view& str, wchar_t* buffer, size_t bufferSize)
		{
			int written = MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), buffer, static_cast<int>(bufferSize));
			return written > 0;
		}

		size_t WStringToStringSize(const wchar_t* str, size_t len)
		{
			int size = WideCharToMultiByte(CP_UTF8, 0, str, static_cast<int>(len), nullptr, 0, nullptr, nullptr);
			return size > 0 ? static_cast<size_t>(size) : 0;
		}

		bool WStringToString(const wchar_t* str, size_t len, char* buffer, size_t bufferSize)
		{
			int written = WideCharToMultiByte(CP_UTF8, 0, str, static_cast<int>(len), buffer, static_cast<int>(bufferSize), nullptr, nullptr);
			return written > 0;
		}
#endif
	}
}
