#pragma once
#include "HodEngine/Core/Export.hpp"

#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Document/DocumentReader.hpp"
#include "HodEngine/Core/String.hpp"
#include "HodEngine/Core/StringView.hpp"

#include <string_view>

namespace hod::inline core
{
	/// @brief Reads a document from JSON: bytes (DocumentReader), or a text. Read in place, to its size: nothing copied, nothing read after it.
	/// A document is an object; JSON's null isn't one of its values, nor an empty key (it marks an array's element)
	class HOD_CORE_API DocumentReaderJson : public DocumentReader
	{
	public:
		DocumentReaderJson() = default;
		DocumentReaderJson(const DocumentReaderJson&) = delete;
		DocumentReaderJson(DocumentReaderJson&&) = delete;
		~DocumentReaderJson() override = default;

		DocumentReaderJson& operator=(const DocumentReaderJson&) = delete;
		DocumentReaderJson& operator=(DocumentReaderJson&&) = delete;

	public:
		/// @param text Its JSON (a String, a text of the clipboard...), never a path: Read(document, path) reads a file
		bool ReadText(Document& document, StringView text);

	protected:
		bool PopulateDocument(Document& document, const void* data, uint32_t size) override;

	private:
		bool ParseObject(DocumentNode& node);
		bool ParseArray(DocumentNode& node);
		bool ParseValue(DocumentNode& node);
		bool ParseNumber(DocumentNode& node);
		/// @param value Its characters, escapes decoded: in the text, or in _decoded when it has escapes, until the next string is read
		bool ParseString(std::string_view& value);
		bool ParseEscape();

		void SkipWhiteSpace();
		/// @return The character at the cursor, '\0' at the end (never a character of a JSON outside its strings)
		char Peek() const;
		/// @return true once it is passed, the cursor left where it is otherwise
		bool Match(char character);
		bool Match(std::string_view word);
		/// @return false, after an error saying what was expected and where (its line and column, for a text written by hand)
		bool Error(std::string_view what) const;

	private:
		const char* _begin = nullptr;
		const char* _cursor = nullptr;
		const char* _end = nullptr;
		String      _decoded; // A string with escapes, decoded
	};
}
