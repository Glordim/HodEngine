if (APPLE)
	project(Core LANGUAGES CXX OBJCXX)
else()
	project(Core LANGUAGES CXX)
endif()

if (ANDROID)
	CollectSourceFiles(${PROJECT_SOURCE_DIR} Srcs Includes EXCLUDES FileSystemWatcher)
else()
	CollectSourceFiles(${PROJECT_SOURCE_DIR} Srcs Includes)
endif()

assign_source_group(${Srcs}) # for VS

add_library(Core ${LIB_TYPE} ${Srcs} ${Includes})
add_library(HodEngine::Core ALIAS Core)
hod_target_natvis(Core)

set_target_properties(Core PROPERTIES
	FOLDER "HodEngine"
)
target_include_directories(Core PUBLIC
	$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/Sources>
	$<INSTALL_INTERFACE:include>
)
target_precompile_headers(Core PRIVATE $<$<COMPILE_LANGUAGE:CXX>:"${CMAKE_CURRENT_SOURCE_DIR}/Pch.hpp">)

if (APPLE)
	find_library(COREFOUNDATION_LIBRARY CoreFoundation)
	find_library(CORESERVICES_LIBRARY CoreServices)
	find_library(COCOA_LIBRARY Cocoa)
	set(PLATFORM_LIBS ${COREFOUNDATION_LIBRARY} ${CORESERVICES_LIBRARY} ${COCOA_LIBRARY})
elseif(ANDROID)
	find_library(ANDROID_LIBRARY android)
	set(PLATFORM_LIBS ${ANDROID_LIBRARY} log)
elseif(WIN32)
	set(PLATFORM_LIBS "Dbghelp.lib")
else()
	set(PLATFORM_LIBS uuid)
endif()

target_link_libraries(Core
	PRIVATE ${PLATFORM_LIBS} $<$<BOOL:${WIN32}>:WindowsHModular::WindowsHModular> xxHash::xxhash zstd::libzstd
	PUBLIC fmt::fmt
)

if(APPLE)
	# Each .mm file auto-links libobjc via an embedded linker directive;
	# with several .mm files in this target, Xcode's linker sees "-lobjc"
	# more than once and warns. CMP0156 doesn't cover this (it only
	# de-duplicates libraries CMake itself puts on the link line).
	target_link_options(Core PRIVATE "-Wl,-no_warn_duplicate_libraries")
endif()

# HOD_SHIPPING: what is delivered to the players, none of what helps to develop (see CMake/BuildConfigs.cmake), seen by every library and the
# project's code through Core, in the config of the program built (a project's, from the engine's exported targets)
target_compile_definitions(Core
	PUBLIC ${HOD_PLATFORM_DEFINE} $<$<CONFIG:Shipping>:HOD_SHIPPING>
)

if(WIN32)
	# Windows.h without its min and max macros, whoever includes it, in the engine and the project's code: they break std::numeric_limits<T>::max()
	# in any header included after it
	target_compile_definitions(Core PUBLIC NOMINMAX)
endif()

if(NOT BUILD_SHARED_LIBS)
	# HOD_MONOLITHIC: everything linked in one binary (an application build), seen by every library and the application through Core: the modules'
	# entry points get unique names (see HOD_STARTUP_MODULE)
	target_compile_definitions(Core PUBLIC HOD_CORE_STATIC HOD_MONOLITHIC)
else()
	target_compile_definitions(Core PRIVATE HOD_CORE_EXPORT)
endif()

hod_install_lib(Core)

option(ENABLE_SUPERLUMINAL_PROFILER "Enable Superluminal profiler (ignored in Shipping)" OFF)
if(ENABLE_SUPERLUMINAL_PROFILER)
	list(APPEND CMAKE_MODULE_PATH "C:/Program Files/Superluminal/Performance/API")
	find_package(SuperluminalAPI REQUIRED)
	target_link_libraries(Core PRIVATE $<$<NOT:$<CONFIG:Shipping>>:${SuperluminalAPI_LIBS_RELEASE}>)
	target_include_directories(Core PRIVATE ${SuperluminalAPI_INCLUDE_DIRS})
	target_compile_definitions(Core PRIVATE $<$<NOT:$<CONFIG:Shipping>>:HOD_USE_SUPERLIMINAL_PROFILER>)
	# A profiler compiled: the PROFILER_ macros in the code of what links Core (see Profiler.hpp), empty without it
	target_compile_definitions(Core PUBLIC $<$<NOT:$<CONFIG:Shipping>>:HOD_PROFILER_ENABLED>)
endif()
