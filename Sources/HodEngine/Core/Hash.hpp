#pragma once
#include "HodEngine/Core/Export.hpp"

#include <cstdint>
#include <string_view>

namespace hod::inline core
{
	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	class HOD_CORE_API Hash
	{
	public:
		static constexpr uint64_t FNV_64_PRIME = 1099511628211ULL;
		static constexpr uint64_t FNV_64_BASIS = 14695981039346656037ULL;

	public:
		/// @brief FNV-1 of its characters, to its size (a view of a text has no null after it)
		/// @param basis Another hash, to hash values together
		static constexpr uint64_t ComputeFnv64(const std::string_view& str, uint64_t basis = FNV_64_BASIS)
		{
			uint64_t hash = basis;
			for (char character : str)
			{
				hash *= FNV_64_PRIME;
				hash ^= static_cast<uint64_t>(character);
			}
			return hash;
		}

		/// @brief ComputeFnv64 at compile time, a constant only (a literal: a class's name): the same value
		static consteval uint64_t CompilationTimeFnv64(const std::string_view& str)
		{
			return ComputeFnv64(str);
		}

		static uint64_t ComputeXxh3_64(const std::string_view& str);
		static uint64_t ComputeXxh3_64(const void* input, size_t length);
		static void* ComputeXxh3_64_Cumulated(void* state, const void* input, size_t length);
		static uint64_t ComputeXxh3_64_Result(void* state);
	};
}
