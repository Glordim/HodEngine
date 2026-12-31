#pragma once
#include "HodEngine/Core/Export.hpp"

#include <HodEngine/Core/FileSystem/Path.hpp>
#include <stdint.h>

namespace hod::inline core
{
	class Stream;
	class String;
	class Document;

	/// @brief Reads a document from what its format wrote: each format's reader (DocumentReaderJson) given the bytes and their size, nothing
	/// after them (a null neither: a binary format has no need of one); a text format reads a text too (DocumentReaderJson::ReadText)
	class HOD_CORE_API DocumentReader
	{
	public:
		DocumentReader() = default;
		DocumentReader(const DocumentReader&) = delete;
		DocumentReader(DocumentReader&&) = delete;
		virtual ~DocumentReader() = default;

		DocumentReader& operator=(const DocumentReader&) = delete;
		DocumentReader& operator=(DocumentReader&&) = delete;

	public:
		bool Read(Document& document, const Path& path);
		/// @brief Refused: a String or a char* converts to a Path, but may hold a text (the call would read a file named by it); say which,
		/// a Path or DocumentReaderJson::ReadText
		bool Read(Document& document, const String& pathOrText) = delete;
		bool Read(Document& document, const char* pathOrText) = delete;
		/// @param size Its bytes from its position, 0: what is left of it
		bool Read(Document& document, Stream& stream, uint32_t size = 0);
		/// @brief Read in place, nothing copied
		/// @param data Its size bytes, nothing expected after them
		bool Read(Document& document, const void* data, uint32_t size);

	protected:
		/// @param document Empty
		/// @param data Its size bytes, nothing after them to read (a null neither)
		virtual bool PopulateDocument(Document& document, const void* data, uint32_t size) = 0;
	};
}
