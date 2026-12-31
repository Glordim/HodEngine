#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Document/DocumentWriterJson.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/Stream/MemoryStream.hpp"
#include "HodEngine/Core/Stream/Stream.hpp"
#include "HodEngine/Core/String.hpp"

#include <cassert>
#include <charconv>
#include <cmath>

namespace hod::inline core
{
	namespace
	{
		/// @brief Shortest representation that reads back to the same value. JSON has no infinity: one is written as
		/// a number too large for any floating point type (1e999), which DocumentReaderJson (strtod) reads back as an
		/// infinity. Nor NaN, which can't be kept: written as 0, with an error.
		template<typename _Type_>
		void WriteFloatingPoint(_Type_ value, Stream& stream)
		{
			if (std::isinf(value))
			{
				if (value > 0)
				{
					stream.Write("1e999", 5);
				}
				else
				{
					stream.Write("-1e999", 6);
				}
				return;
			}
			if (std::isnan(value))
			{
				OUTPUT_ERROR("DocumentWriterJson: NaN can't be written in JSON, written as 0");
				stream.Write("0.0", 3);
				return;
			}

			char                 buffer[256];
			std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::scientific);
			assert(result.ec == std::errc());
			stream.Write(buffer, (uint32_t)(result.ptr - buffer));
		}

		/// @brief A key or a string value, between its quotes: '"' and '\' escaped, and every control character (\n, \t... their short
		/// escape, the others \u00XX: JSON refuses them as they are); the rest, UTF-8 included, as it is
		void WriteString(const String& value, Stream& stream)
		{
			stream.Write("\"", 1);
			const char* run = value.CStr(); // What is still to write as it is
			const char* end = run + value.Size();
			for (const char* character = run; character != end; ++character)
			{
				const unsigned char byte = static_cast<unsigned char>(*character);
				char                escape[6] = {'\\', 0, 0, 0, 0, 0};
				uint32_t            escapeSize = 2;
				switch (byte)
				{
					case '"': escape[1] = '"'; break;
					case '\\': escape[1] = '\\'; break;
					case '\b': escape[1] = 'b'; break;
					case '\f': escape[1] = 'f'; break;
					case '\n': escape[1] = 'n'; break;
					case '\r': escape[1] = 'r'; break;
					case '\t': escape[1] = 't'; break;
					default:
						if (byte >= 0x20)
						{
							continue;
						}
						escape[1] = 'u';
						escape[2] = '0';
						escape[3] = '0';
						escape[4] = "0123456789abcdef"[byte >> 4];
						escape[5] = "0123456789abcdef"[byte & 0xF];
						escapeSize = 6;
						break;
				}
				stream.Write(run, static_cast<uint32_t>(character - run));
				stream.Write(escape, escapeSize);
				run = character + 1;
			}
			stream.Write(run, static_cast<uint32_t>(end - run));
			stream.Write("\"", 1);
		}
	}

	DocumentWriterJson::DocumentWriterJson(Style style)
	: _style(style)
	{
	}

	bool DocumentWriterJson::WriteText(Document& document, String& text)
	{
		MemoryStream memoryStream;
		if (Write(document, memoryStream) == false)
		{
			return false;
		}
		text = String(static_cast<const char*>(memoryStream.GetBuffer()), memoryStream.GetSize());
		return true;
	}

	bool DocumentWriterJson::WriteDocument(Document& document, Stream& stream)
	{
		return WriteNode(document.GetRootNode(), stream);
	}

	bool DocumentWriterJson::WriteNode(const DocumentNode& node, Stream& stream)
	{
		if (_style == Style::Indented)
		{
			for (uint32_t i = 0; i < _indentation; ++i)
			{
				stream.Write("\t", 1);
			}
		}

		const String& name = node.GetName();
		if (name.Size() > 0)
		{
			WriteString(name, stream);
			stream.Write(":", 1);

			if (_style == Style::Indented)
			{
				stream.Write(" ", 1);
			}
		}

		switch (node.GetType())
		{
			case DocumentNode::Type::Object:
			{
				DocumentNode* child = node.GetFirstChild();
				if (child == nullptr)
				{
					stream.Write("{}", 2);
				}
				else
				{
					stream.Write("{", 1);
					if (_style == Style::Indented)
					{
						++_indentation;
						stream.Write("\n", 1);
					}
					while (child != nullptr)
					{
						WriteNode(*child, stream);
						child = child->GetNextSibling();
						if (child != nullptr)
						{
							stream.Write(",", 1);
							if (_style == Style::Indented)
							{
								stream.Write("\n", 1);
							}
						}
					}
					if (_style == Style::Indented)
					{
						--_indentation;
						stream.Write("\n", 1);
						for (uint32_t i = 0; i < _indentation; ++i)
						{
							stream.Write("\t", 1);
						}
					}
					stream.Write("}", 1);
				}
			}
			break;

			case DocumentNode::Type::Array:
			{
				DocumentNode* child = node.GetFirstChild();
				if (child == nullptr)
				{
					stream.Write("[]", 2);
				}
				else
				{
					stream.Write("[", 1);
					if (_style == Style::Indented)
					{
						++_indentation;
						stream.Write("\n", 1);
					}
					while (child != nullptr)
					{
						WriteNode(*child, stream);
						child = child->GetNextSibling();
						if (child != nullptr)
						{
							stream.Write(",", 1);
							if (_style == Style::Indented)
							{
								stream.Write("\n", 1);
							}
						}
					}
					if (_style == Style::Indented)
					{
						--_indentation;
						stream.Write("\n", 1);
						for (uint32_t i = 0; i < _indentation; ++i)
						{
							stream.Write("\t", 1);
						}
					}
					stream.Write("]", 1);
				}
			}
			break;

			case DocumentNode::Type::Bool:
			{
				if (node.GetBool() == true)
				{
					stream.Write("true", 4);
				}
				else
				{
					stream.Write("false", 5);
				}
			}
			break;

			case DocumentNode::Type::Int8:
			{
				char                 buffer[256];
				std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), node.GetInt8());
				assert(result.ec == std::errc());
				stream.Write(buffer, (uint32_t)(result.ptr - buffer));
			}
			break;

			case DocumentNode::Type::Int16:
			{
				char                 buffer[256];
				std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), node.GetInt16());
				assert(result.ec == std::errc());
				stream.Write(buffer, (uint32_t)(result.ptr - buffer));
			}
			break;

			case DocumentNode::Type::Int32:
			{
				char                 buffer[256];
				std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), node.GetInt32());
				assert(result.ec == std::errc());
				stream.Write(buffer, (uint32_t)(result.ptr - buffer));
			}
			break;

			case DocumentNode::Type::Int64:
			{
				char                 buffer[256];
				std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), node.GetInt64());
				assert(result.ec == std::errc());
				stream.Write(buffer, (uint32_t)(result.ptr - buffer));
			}
			break;

			case DocumentNode::Type::UInt8:
			{
				char                 buffer[256];
				std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), node.GetUInt8());
				assert(result.ec == std::errc());
				stream.Write(buffer, (uint32_t)(result.ptr - buffer));
			}
			break;

			case DocumentNode::Type::UInt16:
			{
				char                 buffer[256];
				std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), node.GetUInt16());
				assert(result.ec == std::errc());
				stream.Write(buffer, (uint32_t)(result.ptr - buffer));
			}
			break;

			case DocumentNode::Type::UInt32:
			{
				char                 buffer[256];
				std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), node.GetUInt32());
				assert(result.ec == std::errc());
				stream.Write(buffer, (uint32_t)(result.ptr - buffer));
			}
			break;

			case DocumentNode::Type::UInt64:
			{
				char                 buffer[256];
				std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), node.GetUInt64());
				assert(result.ec == std::errc());
				stream.Write(buffer, (uint32_t)(result.ptr - buffer));
			}
			break;

			case DocumentNode::Type::Float32:
			{
				WriteFloatingPoint(node.GetFloat32(), stream);
			}
			break;

			case DocumentNode::Type::Float64:
			{
				WriteFloatingPoint(node.GetFloat64(), stream);
			}
			break;

			case DocumentNode::Type::String:
			{
				WriteString(node.GetString(), stream);
			}
			break;

			default: break;
		}

		return true;
	}
}
