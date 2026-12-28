#pragma once
#include "HodEngine/Core/Export.hpp"
#include <HodEngine/Core/Output/Output.hpp>
#include <HodEngine/Core/SourceLocation.hpp>

#include "HodEngine/Core/String.hpp"
#include "HodEngine/Core/Vector.hpp"
#include <fmt/format.h>

// An output is written "[Type] text", in every config without its location: given to OutputService (HOD_SOURCE_LOCATION), a console's
// work to show it. In Shipping no message: its arguments compiled (the format checked, a variable only written for it used) but never
// evaluated, nothing of it left in the executable
#if defined(HOD_SHIPPING)
	#define OUTPUT_MESSAGE(...)                                                                              \
		do                                                                                                   \
		{                                                                                                    \
			if constexpr (false)                                                                             \
			{                                                                                                \
				hod::OutputService::AddOutput(HOD_SOURCE_LOCATION, hod::Output::Type::Message, __VA_ARGS__); \
			}                                                                                                \
		} while (0);
#else
	#define OUTPUT_MESSAGE(...) hod::OutputService::AddOutput(HOD_SOURCE_LOCATION, hod::Output::Type::Message, __VA_ARGS__);
#endif
#define OUTPUT_WARNING(...) hod::OutputService::AddOutput(HOD_SOURCE_LOCATION, hod::Output::Type::Warning, __VA_ARGS__);
#define OUTPUT_ERROR(...) hod::OutputService::AddOutput(HOD_SOURCE_LOCATION, hod::Output::Type::Error, __VA_ARGS__);

namespace hod::inline core
{
	consteval std::string_view CurrentScope(const char* prettyFunction) noexcept
	{
		std::string_view sig(prettyFunction);

		const auto paren = sig.find('(');
		if (paren != std::string_view::npos)
			sig = sig.substr(0, paren);

		const auto space = sig.rfind(' ');
		if (space != std::string_view::npos)
			sig = sig.substr(space + 1);

		if (sig.starts_with("hod::"))
			sig.remove_prefix(5);

		return sig;
	}
}

#define OUTPUT_FUNCTION_ERROR(Function, Reason) OUTPUT_ERROR("{}::{}: {}", hod::CurrentScope(__PRETTY_FUNCTION__), #Function, Reason);

namespace hod::inline core
{
	class OutputBucket;

	/// @brief
	class HOD_CORE_API OutputService
	{
	public:
		/// Written "[Type] content": fileName and lineNumber (HOD_SOURCE_LOCATION, nullptr and 0 in Shipping) aren't written in the text
		static void AddOutput(const char* fileName, int lineNumber, Output::Type type, const char* format);

		template<typename... Args>
		static void AddOutput(const char* fileName, int lineNumber, Output::Type type, fmt::format_string<Args...> format, Args&&... args);

		static void PushBucket(OutputBucket& bucket);
		static void PopBucket();

		/// What its destinations still hold written now (stdout is buffered once redirected): before a crash (an assert)
		static void Flush();

	private:
		OutputService() = delete;
		OutputService(const OutputService&) = delete;
		OutputService(OutputService&&) = delete;
		~OutputService() = delete;

		OutputService& operator=(const OutputService&) = delete;
		OutputService& operator=(OutputService&&) = delete;

	private:
		static void PlatformOutput(Output::Type type, const String& content);
		static void PlatformFlush();
	};

	/// @brief
	/// @tparam ...Args
	/// @param fileName
	/// @param lineNumber
	/// @param type
	/// @param format
	/// @param ...args
	template<typename... Args>
	void OutputService::AddOutput(const char* fileName, int lineNumber, Output::Type type, fmt::format_string<Args...> format, Args&&... args)
	{
		String content = fmt::vformat(format.get(), fmt::make_format_args(args...)).c_str();
		AddOutput(fileName, lineNumber, type, content.CStr());
	}
}
