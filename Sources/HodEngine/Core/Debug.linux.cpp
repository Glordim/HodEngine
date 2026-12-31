#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Assert.hpp"
#include "HodEngine/Core/Debug.hpp"
#include "HodEngine/Core/StringConversion.hpp"

#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>

namespace hod::inline core
{
	bool Debug::IsDebuggerAttached()
	{
		FILE* file = fopen("/proc/self/status", "r");
		if (!file)
		{
			return false;
		}

		char line[256];
		while (fgets(line, sizeof(line), file))
		{
			if (strncmp(line, "TracerPid:", 10) == 0)
			{
				fclose(file);
				// "TracerPid:\t1234\n": its number between white space, 0 without a debugger
				StringView value(line + 10);
				while (value.Empty() == false && (value.Front() == ' ' || value.Front() == '\t'))
				{
					value.RemovePrefix(1);
				}
				while (value.Empty() == false && (value.Back() == '\n' || value.Back() == '\r' || value.Back() == ' '))
				{
					value.RemoveSuffix(1);
				}
				uint32_t tracerPid = 0;
				return StringConversion::ParseInt(value, tracerPid) && tracerPid != 0;
			}
		}

		fclose(file);
		return false;
	}

	/// @brief
	/// @param callstack
	/// @param maxSize
	/// @return
	uint32_t Debug::GetCallstack(void** callstack, uint32_t maxSize)
	{
		return backtrace(callstack, maxSize);
	}

	/// @brief
	/// @param addr
	/// @return
	String Debug::GetSymbol(void* addr)
	{
		String symbol = "NOT_FOUND";

		char** symbols = backtrace_symbols(&addr, 1);
		if (symbols == nullptr)
		{
			perror("backtrace_symbols");
			exit(EXIT_FAILURE);
		}
		else
		{
			char* mangledName = nullptr;
			char* offsetBegin = nullptr;
			char* offsetEnd = nullptr;
			for (char* c = symbols[0]; *c; ++c)
			{
				if (*c == '(')
				{
					mangledName = c + 1;
				}
				else if (*c == '+')
				{
					offsetBegin = c;
				}
				else if (*c == ')')
				{
					offsetEnd = c;
					break;
				}
			}

			if (mangledName && offsetBegin && offsetEnd && mangledName < offsetBegin)
			{
				char   demangledBuffer[512];
				size_t demangledBufferLen = sizeof(demangledBuffer);

				int status;
				*offsetBegin = '\0';
				char* demangledSymbol = abi::__cxa_demangle(mangledName, demangledBuffer, &demangledBufferLen, &status);
				if (status == 0)
				{
					symbol = demangledSymbol;
				}
				else
				{
					symbol = symbols[0];
				}
			}
			else
			{
				symbol = symbols[0];
			}
			free(symbols);
		}

		return symbol;
	}

	bool Debug::GetSymbolInfo(void* addr, SymbolInfo& symbolInfo, bool demangle)
	{
		Dl_info info;
		if (dladdr(addr, &info) == 0)
		{
			return false;
		}

		symbolInfo._address = info.dli_saddr;
		symbolInfo._module = info.dli_fname;
		symbolInfo._function = info.dli_sname;
		symbolInfo._line = 0;

		if (demangle)
		{
			int   status;
			char* demangledSymbol = abi::__cxa_demangle(info.dli_sname, nullptr, nullptr, &status);
			if (status == 0)
			{
				symbolInfo._function = demangledSymbol;
				free(demangledSymbol);
			}
		}

		return true;
	}
}
