#pragma once
#include "HodEngine/Core/Export.hpp"

#include <HodEngine/Core/FileSystem/Path.hpp>

namespace hod::inline core
{
	class Stream;
	class String;
	class Document;

	/// @brief Writes a document in its format: bytes, to a file or a stream; a text format gives its text too (DocumentWriterJson::WriteText)
	class HOD_CORE_API DocumentWriter
	{
	public:
		DocumentWriter() = default;
		DocumentWriter(const DocumentWriter&) = delete;
		DocumentWriter(DocumentWriter&&) = delete;
		virtual ~DocumentWriter() = default;

		DocumentWriter& operator=(const DocumentWriter&) = delete;
		DocumentWriter& operator=(DocumentWriter&&) = delete;

	public:
		bool Write(Document& document, const Path& path);
		/// @brief Refused: a String or a char* converts to a Path, but may be meant for a text (the call would write a file named by it); say
		/// which, a Path or DocumentWriterJson::WriteText
		bool Write(Document& document, const String& pathOrText) = delete;
		bool Write(Document& document, const char* pathOrText) = delete;
		bool Write(Document& document, Stream& stream);

	protected:
		virtual bool WriteDocument(Document& document, Stream& stream) = 0;
	};
}
