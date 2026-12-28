#pragma once

// Where a message or an assert is written in the sources, as the arguments (const char* file, int line) of what reports it (OUTPUT_MESSAGE,
// OUTPUT_WARNING, OUTPUT_ERROR, Assert): only an assert writes it (its condition doesn't say where it is), a message's given to OutputService
// for a console to show. None in Shipping (nullptr, 0), which keeps no path of the build machine in what it delivers
#if defined(HOD_SHIPPING)
	#define HOD_SOURCE_LOCATION nullptr, 0
#else
	#define HOD_SOURCE_LOCATION __FILE__, __LINE__
#endif
