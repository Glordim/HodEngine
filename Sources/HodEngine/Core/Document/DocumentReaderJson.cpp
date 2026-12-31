#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Document/DocumentReaderJson.hpp"

#include "HodEngine/Core/Output/OutputService.hpp"

#include <charconv>
#include <cstdlib>
#include <cstring>

namespace hod::inline core
{
	namespace
	{
		bool IsDigit(char character)
		{
			return character >= '0' && character <= '9';
		}

		/// @brief A code point in UTF-8, as the document's strings are
		void AppendUtf8(String& string, uint32_t codePoint)
		{
			if (codePoint < 0x80)
			{
				string.PushBack(static_cast<char>(codePoint));
			}
			else if (codePoint < 0x800)
			{
				string.PushBack(static_cast<char>(0xC0 | (codePoint >> 6)));
				string.PushBack(static_cast<char>(0x80 | (codePoint & 0x3F)));
			}
			else if (codePoint < 0x10000)
			{
				string.PushBack(static_cast<char>(0xE0 | (codePoint >> 12)));
				string.PushBack(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
				string.PushBack(static_cast<char>(0x80 | (codePoint & 0x3F)));
			}
			else
			{
				string.PushBack(static_cast<char>(0xF0 | (codePoint >> 18)));
				string.PushBack(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
				string.PushBack(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
				string.PushBack(static_cast<char>(0x80 | (codePoint & 0x3F)));
			}
		}
	}

	bool DocumentReaderJson::ReadText(Document& document, StringView text)
	{
		return Read(document, text.Data(), text.Size());
	}

	/// @brief Its size bytes in place, the cursor never past them: an object, then nothing but white space
	bool DocumentReaderJson::PopulateDocument(Document& document, const void* data, uint32_t size)
	{
		_begin = static_cast<const char*>(data);
		_cursor = _begin;
		_end = _begin + size;

		SkipWhiteSpace();
		bool result = ParseObject(document.GetRootNode());
		if (result)
		{
			SkipWhiteSpace();
			if (_cursor != _end)
			{
				result = Error("nothing expected after the document's object");
			}
		}

		_begin = nullptr;
		_cursor = nullptr;
		_end = nullptr;
		_decoded.Clear();
		return result;
	}

	/// @brief
	/// @param node
	/// @return
	bool DocumentReaderJson::ParseObject(DocumentNode& node)
	{
		if (Match('{') == false)
		{
			return Error("'{' expected");
		}
		SkipWhiteSpace();
		if (Match('}'))
		{
			return true;
		}

		while (true)
		{
			std::string_view key;
			const char*      keyStart = _cursor;
			if (Peek() != '"')
			{
				return Error("a key expected");
			}
			if (ParseString(key) == false)
			{
				return false;
			}
			if (key.empty())
			{
				_cursor = keyStart;
				return Error("an empty key (a document's array elements are the ones without a name)");
			}
			DocumentNode& child = node.AddChild(key);

			SkipWhiteSpace();
			if (Match(':') == false)
			{
				return Error("':' expected after a key");
			}
			SkipWhiteSpace();
			if (ParseValue(child) == false)
			{
				return false;
			}

			SkipWhiteSpace();
			if (Match('}'))
			{
				return true;
			}
			if (Match(',') == false)
			{
				return Error("',' or '}' expected");
			}
			SkipWhiteSpace();
		}
	}

	/// @brief
	/// @param node
	/// @return
	bool DocumentReaderJson::ParseArray(DocumentNode& node)
	{
		if (Match('[') == false)
		{
			return Error("'[' expected");
		}
		node.SetType(DocumentNode::Type::Array); // An empty one too: its elements make it one, it has none
		SkipWhiteSpace();
		if (Match(']'))
		{
			return true;
		}

		while (true)
		{
			if (ParseValue(node.AddChild("")) == false)
			{
				return false;
			}

			SkipWhiteSpace();
			if (Match(']'))
			{
				return true;
			}
			if (Match(',') == false)
			{
				return Error("',' or ']' expected");
			}
			SkipWhiteSpace();
		}
	}

	/// @brief
	/// @param node
	/// @return
	bool DocumentReaderJson::ParseValue(DocumentNode& node)
	{
		const char character = Peek();
		if (character == '{')
		{
			return ParseObject(node);
		}
		if (character == '[')
		{
			return ParseArray(node);
		}
		if (character == '"')
		{
			std::string_view value;
			if (ParseString(value) == false)
			{
				return false;
			}
			node.SetString(value);
			return true;
		}
		if (character == '-' || IsDigit(character))
		{
			return ParseNumber(node);
		}
		if (Match("true"))
		{
			node.SetBool(true);
			return true;
		}
		if (Match("false"))
		{
			node.SetBool(false);
			return true;
		}
		if (character == 'n' && _end - _cursor >= 4 && std::memcmp(_cursor, "null", 4) == 0)
		{
			return Error("null, which isn't a value of a document");
		}
		return Error("a value expected");
	}

	/// @brief JSON's grammar: -?(0|[1-9][0-9]*)(.[0-9]+)?([eE][+-]?[0-9]+)?; an integer is a UInt64, a negative one an Int64, any other a Float64
	/// (JSON doesn't write the types: the widest of each kind)
	bool DocumentReaderJson::ParseNumber(DocumentNode& node)
	{
		const char* start = _cursor;
		const bool  isNegative = Match('-');
		if (Match('0') == false)
		{
			if (IsDigit(Peek()) == false)
			{
				return Error("a digit expected");
			}
			while (IsDigit(Peek()))
			{
				++_cursor;
			}
		}

		bool isFloatingPoint = false;
		if (Match('.'))
		{
			isFloatingPoint = true;
			if (IsDigit(Peek()) == false)
			{
				return Error("a digit expected after '.'");
			}
			while (IsDigit(Peek()))
			{
				++_cursor;
			}
		}
		if (Match('e') || Match('E'))
		{
			isFloatingPoint = true;
			if (Match('+') == false)
			{
				Match('-');
			}
			if (IsDigit(Peek()) == false)
			{
				return Error("a digit expected in the exponent");
			}
			while (IsDigit(Peek()))
			{
				++_cursor;
			}
		}
		const uint32_t length = static_cast<uint32_t>(_cursor - start);

		if (isFloatingPoint)
		{
			// std::from_chars has no floating point in libc++ (Android, macOS): strtod, which reads to a null, given a copy ended by one.
			// 1e999 is an infinity (DocumentWriterJson writes one so), too small a 0: what strtod gives
			char        buffer[64];
			String      longCopy; // A number written by hand, longer than the shortest form of any double
			const char* text = buffer;
			if (length < sizeof(buffer))
			{
				std::memcpy(buffer, start, length);
				buffer[length] = '\0';
			}
			else
			{
				longCopy.Assign(start, length);
				text = longCopy.CStr();
			}
			node.SetFloat64(std::strtod(text, nullptr));
			return true;
		}

		if (isNegative)
		{
			int64_t                value = 0;
			std::from_chars_result result = std::from_chars(start, _cursor, value);
			if (result.ec != std::errc())
			{
				_cursor = start;
				return Error("an integer too small for an Int64");
			}
			node.SetInt64(value);
		}
		else
		{
			uint64_t               value = 0;
			std::from_chars_result result = std::from_chars(start, _cursor, value);
			if (result.ec != std::errc())
			{
				_cursor = start;
				return Error("an integer too large for a UInt64");
			}
			node.SetUInt64(value);
		}
		return true;
	}

	/// @brief Without an escape, in the text itself, nothing copied
	bool DocumentReaderJson::ParseString(std::string_view& value)
	{
		if (Match('"') == false)
		{
			return Error("'\"' expected");
		}

		const char* run = _cursor; // What is still to copy to _decoded once an escape is found
		bool        hasEscape = false;
		while (true)
		{
			if (_cursor == _end)
			{
				return Error("a string without its closing '\"'");
			}

			const char character = *_cursor;
			if (character == '"')
			{
				if (hasEscape)
				{
					_decoded.Append(std::string_view(run, _cursor - run));
					value = std::string_view(_decoded.CStr(), _decoded.Size());
				}
				else
				{
					value = std::string_view(run, _cursor - run);
				}
				++_cursor;
				return true;
			}
			if (static_cast<unsigned char>(character) < 0x20)
			{
				return Error("a control character in a string (written as an escape: \\n, \\t, \\u0001...)");
			}
			if (character != '\\')
			{
				++_cursor;
				continue;
			}

			if (hasEscape == false)
			{
				hasEscape = true;
				_decoded.Clear();
			}
			_decoded.Append(std::string_view(run, _cursor - run));
			++_cursor;
			if (ParseEscape() == false)
			{
				return false;
			}
			run = _cursor;
		}
	}

	/// @brief After its '\': what it stands for added to _decoded. A UTF-16 unit (\uXXXX) in UTF-8, a pair of surrogates one code point,
	/// a half alone U+FFFD (it is no character)
	bool DocumentReaderJson::ParseEscape()
	{
		const char character = Peek();
		if (character == '\0')
		{
			return Error("an escape cut by the end");
		}
		++_cursor;

		switch (character)
		{
			case '"': _decoded.PushBack('"'); return true;
			case '\\': _decoded.PushBack('\\'); return true;
			case '/': _decoded.PushBack('/'); return true;
			case 'b': _decoded.PushBack('\b'); return true;
			case 'f': _decoded.PushBack('\f'); return true;
			case 'n': _decoded.PushBack('\n'); return true;
			case 'r': _decoded.PushBack('\r'); return true;
			case 't': _decoded.PushBack('\t'); return true;
			case 'u': break;
			default: --_cursor; return Error("an unknown escape");
		}

		// Its 4 hexadecimal digits, nothing less, no sign
		auto parseUnit = [this](uint16_t& unit)
		{
			if (_end - _cursor < 4)
			{
				return false;
			}
			std::from_chars_result result = std::from_chars(_cursor, _cursor + 4, unit, 16);
			if (result.ec != std::errc() || result.ptr != _cursor + 4)
			{
				return false;
			}
			_cursor += 4;
			return true;
		};

		uint16_t unit = 0;
		if (parseUnit(unit) == false)
		{
			return Error("\\u without its 4 hexadecimal digits");
		}

		constexpr uint32_t Replacement = 0xFFFD;
		uint32_t           codePoint = unit;
		if (unit >= 0xD800 && unit <= 0xDBFF) // A first half: its second as the next escape
		{
			codePoint = Replacement;
			const char* afterFirst = _cursor;
			uint16_t    second = 0;
			if (Match("\\u") && parseUnit(second) && second >= 0xDC00 && second <= 0xDFFF)
			{
				codePoint = 0x10000 + ((static_cast<uint32_t>(unit) - 0xD800) << 10) + (static_cast<uint32_t>(second) - 0xDC00);
			}
			else
			{
				_cursor = afterFirst; // What follows read as itself
			}
		}
		else if (unit >= 0xDC00 && unit <= 0xDFFF) // A second half without its first
		{
			codePoint = Replacement;
		}
		AppendUtf8(_decoded, codePoint);
		return true;
	}

	/// @brief
	void DocumentReaderJson::SkipWhiteSpace()
	{
		while (_cursor != _end && (*_cursor == ' ' || *_cursor == '\t' || *_cursor == '\n' || *_cursor == '\r'))
		{
			++_cursor;
		}
	}

	/// @brief
	/// @return
	char DocumentReaderJson::Peek() const
	{
		return _cursor != _end ? *_cursor : '\0';
	}

	/// @brief
	/// @param character
	/// @return
	bool DocumentReaderJson::Match(char character)
	{
		if (_cursor != _end && *_cursor == character)
		{
			++_cursor;
			return true;
		}
		return false;
	}

	/// @brief
	/// @param word
	/// @return
	bool DocumentReaderJson::Match(std::string_view word)
	{
		if (static_cast<size_t>(_end - _cursor) >= word.size() && std::memcmp(_cursor, word.data(), word.size()) == 0)
		{
			_cursor += word.size();
			return true;
		}
		return false;
	}

	/// @brief
	/// @param what
	/// @return
	bool DocumentReaderJson::Error(std::string_view what) const
	{
		uint32_t    line = 1;
		const char* lineStart = _begin;
		for (const char* character = _begin; character != _cursor; ++character)
		{
			if (*character == '\n')
			{
				++line;
				lineStart = character + 1;
			}
		}
		OUTPUT_ERROR("Json syntax error: {} (line {}, column {})", what, line, static_cast<uint32_t>(_cursor - lineStart) + 1);
		return false;
	}
}
