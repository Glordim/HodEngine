#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Document/DocumentReader.hpp"

#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/Stream/FileStream.hpp"

namespace hod::inline core
{
	bool DocumentReader::Read(Document& document, const Path& path)
	{
		FileStream fileStream;
		if (fileStream.Open(path) == false)
		{
			OUTPUT_ERROR("Can't read document at {}", path.GetString().CStr());
			return false;
		}
		return Read(document, fileStream);
	}

	bool DocumentReader::Read(Document& document, Stream& stream, uint32_t size)
	{
		if (size == 0)
		{
			size = stream.GetSize() - stream.GetPosition(); // What is left of it
			if (size == 0)
			{
				return Read(document, nullptr, 0);
			}
		}

		// Its bytes in memory, read in place there
		uint8_t*   data = DefaultAllocator::GetInstance().Allocate<uint8_t>(size);
		const bool result = stream.Read(data, size) == size && Read(document, data, size);
		DefaultAllocator::GetInstance().Free(data);
		return result;
	}

	bool DocumentReader::Read(Document& document, const void* data, uint32_t size)
	{
		if (document.GetRootNode().GetFirstChild() != nullptr)
		{
			OUTPUT_ERROR("Document not empty");
			return false;
		}

		return PopulateDocument(document, data, size);
	}
}
