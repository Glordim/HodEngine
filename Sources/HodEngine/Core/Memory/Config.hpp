#pragma once
#include "HodEngine/Core/Export.hpp"

// Every allocation tracked with its callstack, those left at the end reported (slow, a big header per block): never in what is delivered to the
// players
#if !defined(HOD_SHIPPING)
	#define HOD_ENABLED_MEMLEAK_DETECTOR
#endif
