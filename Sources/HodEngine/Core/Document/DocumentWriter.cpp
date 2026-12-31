#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Document/DocumentWriter.hpp"

#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/Stream/FileStream.hpp"

namespace hod::inline core
{
	bool DocumentWriter::Write(Document& document, const Path& path)
	{
		FileStream fileStream;
		if (fileStream.Open(path, FileSystem::OpenMode::Write) == false)
		{
			OUTPUT_ERROR("Can't write document at {}", path.GetString().CStr());
			return false;
		}
		return Write(document, fileStream);
	}

	bool DocumentWriter::Write(Document& document, Stream& stream)
	{
		return WriteDocument(document, stream);
	}
}
