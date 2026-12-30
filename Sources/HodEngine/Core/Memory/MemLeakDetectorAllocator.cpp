#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Debug.hpp"
#include "HodEngine/Core/Memory/MemLeakDetectorAllocator.hpp"
#include "HodEngine/Core/OS.hpp"
#include <cstdint>

#if defined(HOD_ENABLED_MEMLEAK_DETECTOR)

	#include <cassert>
	#include <cstdio>
	#include <cstdlib>
	#include <cstring>
	#include <cwchar>

	#if defined(PLATFORM_WINDOWS)
		#include <Windows.h>
	#else
		#include <sys/stat.h>
	#endif

namespace hod::inline core
{
	/// @brief Build the report path (UTF-8) using only OS APIs.
	/// DumpReport runs after every other static is destroyed (FileSystem, OutputService, ...), so it can't rely on them: no allocation either
	/// @param buffer
	/// @param bufferSize
	/// @return
	static bool BuildMemleakReportPath(char* buffer, uint32_t bufferSize)
	{
	#if defined(PLATFORM_WINDOWS)
		// The W functions: the temporary folder is the user's, a name of any language
		wchar_t widePath[1024];
		DWORD   length = GetTempPathW(1024, widePath); // ends with a '\'
		if (length == 0 || length >= 1024 || length + std::wcslen(L"HodEngine\\MemleakReport.txt") + 1 > 1024)
		{
			return false;
		}
		std::wcscat(widePath, L"HodEngine");
		CreateDirectoryW(widePath, nullptr); // fail if already exist, fopen will report real errors
		std::wcscat(widePath, L"\\MemleakReport.txt");
		return WideCharToMultiByte(CP_UTF8, 0, widePath, -1, buffer, static_cast<int>(bufferSize), nullptr, nullptr) > 0;
	#else
		buffer[0] = '\0';
		const char* directoryName = "/tmp/HodEngine";
		const char* fileName = "/MemleakReport.txt";

		if (std::strlen(directoryName) + std::strlen(fileName) + 1 > bufferSize)
		{
			return false;
		}

		std::strcat(buffer, directoryName);
		mkdir(buffer, 0755);
		std::strcat(buffer, fileName);
		return true;
	#endif
	}

	/// @brief The report opened for writing at path (UTF-8), without allocating (see BuildMemleakReportPath)
	static FILE* OpenMemleakReport(const char* path)
	{
	#if defined(PLATFORM_WINDOWS)
		wchar_t widePath[1024];
		if (MultiByteToWideChar(CP_UTF8, 0, path, -1, widePath, 1024) == 0)
		{
			return nullptr;
		}
		return _wfopen(widePath, L"w");
	#else
		return std::fopen(path, "w");
	#endif
	}

	/// @brief The report (UTF-8 path) shown by the app opening its type, without allocating (see BuildMemleakReportPath): not OS::OpenFileWithDefaultApp
	/// on Windows, its text converted to call the W function
	static void ShowMemleakReport(const char* path)
	{
	#if defined(PLATFORM_WINDOWS)
		wchar_t widePath[1024];
		if (MultiByteToWideChar(CP_UTF8, 0, path, -1, widePath, 1024) != 0)
		{
			ShellExecuteW(nullptr, L"open", widePath, nullptr, nullptr, SW_SHOWNORMAL);
		}
	#else
		OS::OpenFileWithDefaultApp(path);
	#endif
	}

	/// @brief
	MemLeakDetectorAllocator::~MemLeakDetectorAllocator()
	{
		DumpReport();
	}

	/// @brief
	/// @param Size
	/// @param alignment
	/// @return
	void* MemLeakDetectorAllocator::AllocateInternal(uint32_t Size, uint32_t alignment)
	{
		if (alignment < alignof(std::max_align_t) || std::has_single_bit(alignment) == false) // check if pow2
		{
			assert(false);
			alignment = alignof(std::max_align_t);
		}

		uint32_t maxPadding = 0;
		if (alignment > 0)
		{
			maxPadding = alignment - 1;
		}

		// [ AllocationHeader ][ padding ][ pointer to header ][ aligned user ptr ]
		uint32_t alignedSize = sizeof(AllocationHeader) + maxPadding + sizeof(AllocationHeader*) + Size;
		alignedSize = (alignedSize + alignment - 1) / alignment * alignment;
		void* allocation = _mallocAllocator.Allocate(alignedSize, alignment);
		if (allocation == nullptr)
		{
			return nullptr;
		}

		AllocationHeader* allocationHeader = static_cast<AllocationHeader*>(allocation);
		allocationHeader->_callstackSize = Debug::GetCallstack(allocationHeader->_callstack.Data(), (uint32_t)allocationHeader->_callstack.Size());
		allocationHeader->_size = Size;
		allocationHeader->_next = nullptr;
		if (_stopAllocationCollect == false)
		{
			_spinLock.Lock();
			allocationHeader->_prev = _lastAlloc;
			if (_firstAlloc == nullptr)
			{
				_firstAlloc = allocationHeader;
			}
			else if (_lastAlloc != nullptr)
			{
				_lastAlloc->_next = allocationHeader;
			}
			_lastAlloc = allocationHeader;
			_spinLock.Unlock();
		}

		uintptr_t rawAddr = reinterpret_cast<uintptr_t>(allocation) + sizeof(AllocationHeader) + sizeof(AllocationHeader*);
		uintptr_t alignedAddr = (rawAddr + alignment - 1) & ~(static_cast<uintptr_t>(alignment) - 1);

		AllocationHeader** pointerToHeader = reinterpret_cast<AllocationHeader**>(alignedAddr - sizeof(AllocationHeader*));
		*pointerToHeader = allocationHeader;

		void* alignedPtr = reinterpret_cast<void*>(alignedAddr);
		std::memset(alignedPtr, 0xA1, Size);
		return alignedPtr;
	}

	/// @brief
	/// @param ptr
	/// @param newSize
	/// @param alignment
	/// @return
	void* MemLeakDetectorAllocator::ReallocateInternal(void* ptr, uint32_t newSize, uint32_t alignment)
	{
		void* allocation = AllocateInternal(newSize, alignment);
		if (ptr != nullptr && allocation != nullptr)
		{
			AllocationHeader* allocationHeader = *reinterpret_cast<AllocationHeader**>(reinterpret_cast<uintptr_t>(ptr) - sizeof(AllocationHeader*));
			uint32_t size = allocationHeader->_size;
			if (newSize < size)
			{
				size = newSize;
			}
			std::memcpy(allocation, ptr, size);
			FreeInternal(ptr);
		}
		return allocation;
	}

	bool MemLeakDetectorAllocator::ResizeInternal(void* /*ptr*/, uint32_t /*newSize*/, uint32_t /*alignment*/)
	{
		return false;
	}

	/// @brief
	/// @param userAddress
	void MemLeakDetectorAllocator::FreeInternal(void* userAddress)
	{
		if (userAddress == nullptr)
		{
			return;
		}

		AllocationHeader* allocationHeader = *reinterpret_cast<AllocationHeader**>(reinterpret_cast<uintptr_t>(userAddress) - sizeof(AllocationHeader*));
		if (_stopAllocationCollect == false)
		{
			_spinLock.Lock();
			if (allocationHeader->_next != nullptr)
			{
				allocationHeader->_next->_prev = allocationHeader->_prev;
			}
			if (allocationHeader->_prev != nullptr)
			{
				allocationHeader->_prev->_next = allocationHeader->_next;
			}
			if (_firstAlloc == allocationHeader)
			{
				_firstAlloc = allocationHeader->_next;
			}
			if (_lastAlloc == allocationHeader)
			{
				_lastAlloc = allocationHeader->_prev;
			}
			_spinLock.Unlock();
		}

		std::memset(userAddress, 0xDE, allocationHeader->_size);
		_mallocAllocator.Free(allocationHeader);
	}

	/// @brief
	/// @return
	bool MemLeakDetectorAllocator::DumpReport()
	{
		bool result = true;

		_spinLock.Lock();
		_stopAllocationCollect = true;
		if (_firstAlloc != nullptr)
		{
			Debug::SymbolInfo symbolInfo;
			symbolInfo._function.Reserve(2048);
			symbolInfo._module.Reserve(2048);

			uint32_t          totalLeak = 0;
			uintmax_t         totalSize = 0;
			AllocationHeader* it = _firstAlloc;
			while (it != nullptr)
			{
				++totalLeak;
				totalSize += it->_size;
				it = it->_next;
			}

			char  memleakReportPath[1024];
			FILE* memleakReport = nullptr;
			if (BuildMemleakReportPath(memleakReportPath, sizeof(memleakReportPath)))
			{
				memleakReport = OpenMemleakReport(memleakReportPath);
			}

			if (memleakReport == nullptr)
			{
				std::fprintf(stderr, "MemoryManagerLeakDetector: Fail to open MemleakReport.txt\n");
				result = false;
			}
			else
			{
				fprintf(memleakReport, "Leak = %u\n", totalLeak);
				fprintf(memleakReport, "Size = %ju\n\n", totalSize);

				it = _firstAlloc;
				while (it != nullptr)
				{
					// fprintf(memleakReport, "Ptr = %p\n", it->_userAddress);
					fprintf(memleakReport, "Size = %u\n", it->_size);
					fprintf(memleakReport, "Callstack :\n");

					for (uint32_t index = 0; index < it->_callstackSize; ++index)
					{
						Debug::GetSymbolInfo(it->_callstack[index], symbolInfo, true);
						fprintf(memleakReport, "\t%-*s %s + %u\n", 24, symbolInfo._module.CStr(), symbolInfo._function.CStr(), symbolInfo._line);
					}

					fprintf(memleakReport, "\n\n");

					it = it->_next;
				}

				fclose(memleakReport);

				std::fprintf(stderr, "MemoryManagerLeakDetector: Memleak detected, report available here %s\n", memleakReportPath);
				ShowMemleakReport(memleakReportPath);
			}
		}
		_stopAllocationCollect = false;
		_spinLock.Unlock();
		return result;
	}
}

#endif
