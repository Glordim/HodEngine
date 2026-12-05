#pragma once
#include <HodEngine/HodEngine.hpp>

#if defined(HOD_PHYSICS2D_STATIC)
	#define HOD_PHYSICS2D_API
#elif defined(HOD_PHYSICS2D_EXPORT)
	#define HOD_PHYSICS2D_API HOD_EXPORT
#else
	#define HOD_PHYSICS2D_API HOD_IMPORT
#endif
