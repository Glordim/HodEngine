#pragma once
#include "HodEngine/Core/Export.hpp"

#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Document/DocumentReader.hpp"
#include "HodEngine/Core/StringView.hpp"

namespace hod::inline core
{
	/// @brief Reads a document from JSON: bytes (DocumentReader), or a text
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
		bool            ParseNode(DocumentNode& node);
		bool            ParseObject(DocumentNode& node);
		bool            ParseArray(DocumentNode& node);
		DocumentNode* ParseKeyAndCreateChildNode(DocumentNode& node);
		bool            ParseValue(DocumentNode& node);

		void SkipWhiteSpace();

	private:
		const char* _cursor = nullptr;
	};
}
