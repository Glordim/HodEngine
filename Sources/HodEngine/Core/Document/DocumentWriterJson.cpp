#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Document/DocumentWriterJson.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/Stream/MemoryStream.hpp"
#include "HodEngine/Core/Stream/Stream.hpp"
#include "HodEngine/Core/String.hpp"

#include <cassert>
#include <charconv>
#include <cmath>
#include <cstring>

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
			stream.Write("\"", 1);
			stream.Write(name.CStr(), name.Size());
			stream.Write("\":", 2);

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
				stream.Write("\"", 1);
				const String& value = node.GetString();
				const char*   pos = std::strpbrk(value.CStr(), "\t\n\r\f\b\"\\");
				if (pos != nullptr)
				{
					String escapedValue = value;
					pos = std::strpbrk(escapedValue.CStr(), "\t\n\r\f\b\"\\");

					while (pos != nullptr)
					{
						switch (*pos)
						{
							case '\t': *const_cast<char*>(pos) = 't'; break;
							case '\n': *const_cast<char*>(pos) = 'n'; break;
							case '\r': *const_cast<char*>(pos) = 'r'; break;
							case '\f': *const_cast<char*>(pos) = 'f'; break;
							case '\b': *const_cast<char*>(pos) = 'b'; break;
							case '\"': *const_cast<char*>(pos) = '"'; break;
							case '\\': *const_cast<char*>(pos) = '\\'; break;
							default: assert(false); break;
						}
						size_t offset = pos - escapedValue.CStr();
						escapedValue.Insert((uint32_t)offset, "\\");
						pos = std::strpbrk(escapedValue.CStr() + offset + 2, "\t\n\r\f\b\"\\");
					}
					stream.Write(escapedValue.CStr(), escapedValue.Size());
				}
				else
				{
					stream.Write(value.CStr(), value.Size());
				}
				stream.Write("\"", 1);
			}
			break;

			default: break;
		}

		return true;
	}
}
