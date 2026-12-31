#pragma once
#include "HodEngine/Core/Export.hpp"

#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Document/DocumentWriter.hpp"

namespace hod::inline core
{
	class Stream;
	class String;

	/// @brief Writes a document as JSON: bytes (DocumentWriter), or its text
	class HOD_CORE_API DocumentWriterJson : public DocumentWriter
	{
	public:
		/// @brief How the text is laid out, the values the same
		enum class Style : uint8_t
		{
			Indented, ///< A line per value, a tab per level: what a person reads or compares (the assets, the settings)
			Compact,  ///< Nothing between the values: what only a program reads again (the cooked resources, the undo snapshots)
		};

	public:
		explicit DocumentWriterJson(Style style = Style::Indented);
		DocumentWriterJson(const DocumentWriterJson&) = delete;
		DocumentWriterJson(DocumentWriterJson&&) = delete;
		~DocumentWriterJson() override = default;

		DocumentWriterJson& operator=(const DocumentWriterJson&) = delete;
		DocumentWriterJson& operator=(DocumentWriterJson&&) = delete;

	public:
		/// @param text Its JSON in place of what it held
		bool WriteText(Document& document, String& text);

	protected:
		bool WriteDocument(Document& document, Stream& stream) override;

	private:
		bool WriteNode(const DocumentNode& node, Stream& stream);

	private:
		Style    _style;
		uint32_t _indentation = 0;
	};
}
