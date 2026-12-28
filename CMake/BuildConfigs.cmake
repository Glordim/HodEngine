# The engine's build configs: CMAKE_BUILD_TYPE (CMAKE_CONFIGURATION_TYPES for a multi-config generator), the engine's and a project's
# (included by Global.cmake, after project(): the flags below are read by the targets created after it; a project gets them through
# HodEngineConfig.cmake). The toolchains give the compiler and what every config shares (warnings, the CRT /MD, _ITERATOR_DEBUG_LEVEL),
# never the flags of a config:
# - Debug: not optimized, to step through everything; built from the sources, not installed with the engine
# - Development: optimized without LTO (a faster link, code a debugger follows better), with its symbols and what helps to develop (the
#   validation layers...): to test a build on a real machine
# - Shipping: what is delivered to the players, optimized with LTO, its symbols generated to be kept aside, none of what helps to develop
#   (HOD_SHIPPING, defined by Core for what links it: no message, the asserts without their file and line), no path of
#   the build machine in the executable (its PDB named without its folder)
# What changes the behavior or the layout of the data (a define) is the same for a whole program, only the optimization could differ from
# one of its libraries to another. NDEBUG in Development and Shipping: the C assert's (ImGui's too), not the engine's Assert
set(HOD_BUILD_CONFIGS Debug Development Shipping)

get_property(HOD_IS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(HOD_IS_MULTI_CONFIG)
	set(CMAKE_CONFIGURATION_TYPES "${HOD_BUILD_CONFIGS}" CACHE STRING "The engine's build configs (see BuildConfigs.cmake)" FORCE)
elseif(NOT CMAKE_BUILD_TYPE IN_LIST HOD_BUILD_CONFIGS)
	# Empty or unknown (Release), CMake would build without any of the flags of a config: not optimized, without a word
	list(JOIN HOD_BUILD_CONFIGS ", " _hodBuildConfigs)
	message(FATAL_ERROR "CMAKE_BUILD_TYPE is '${CMAKE_BUILD_TYPE}': one of ${_hodBuildConfigs} (see BuildConfigs.cmake)")
endif()

if(MSVC) # cl and clang-cl
	set(_hodDebugFlags "/Od /Ob0 /Z7 /RTC1")
	set(_hodOptimizedFlags "/O2 /Z7 /DNDEBUG") # /Z7: the symbols in the objects, a static library's in itself, gathered by the link
	set(_hodDebugLinkFlags "/DEBUG")
	set(_hodOptimizedLinkFlags "/DEBUG /OPT:REF /OPT:ICF /INCREMENTAL:NO") # Without /DEBUG's own defaults: what a link without it does
	set(_hodShippingLinkFlags "/PDBALTPATH:%_PDB%") # The PDB's name only in the executable, not its path on the build machine
	if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
		set(_hodLtoFlags "/clang:-flto=thin") # Bitcode, optimized by lld-link itself
		set(_hodLtoLinkFlags "")
		set(_hodLtoStaticLinkFlags "")
	else()
		set(_hodLtoFlags "/GL")
		set(_hodLtoLinkFlags "/LTCG")
		set(_hodLtoStaticLinkFlags "/LTCG")
	endif()
else() # clang, gcc
	set(_hodDebugFlags "-O0 -g")
	set(_hodOptimizedFlags "-O2 -g -DNDEBUG")
	set(_hodDebugLinkFlags "")
	set(_hodOptimizedLinkFlags "")
	set(_hodShippingLinkFlags "")
	if(CMAKE_CXX_COMPILER_ID MATCHES "Clang") # AppleClang too
		set(_hodLtoFlags "-flto=thin")
	else()
		set(_hodLtoFlags "-flto=auto -ffat-lto-objects") # Fat: the static libraries' archives usable without gcc-ar
	endif()
	set(_hodLtoLinkFlags "${_hodLtoFlags}")
	set(_hodLtoStaticLinkFlags "")
endif()

foreach(_hodLanguage C CXX OBJC OBJCXX)
	set(CMAKE_${_hodLanguage}_FLAGS_DEBUG "${_hodDebugFlags}")
	set(CMAKE_${_hodLanguage}_FLAGS_DEVELOPMENT "${_hodOptimizedFlags}")
	set(CMAKE_${_hodLanguage}_FLAGS_SHIPPING "${_hodOptimizedFlags} ${_hodLtoFlags}")
endforeach()
foreach(_hodBinary EXE SHARED MODULE)
	set(CMAKE_${_hodBinary}_LINKER_FLAGS_DEBUG "${_hodDebugLinkFlags}")
	set(CMAKE_${_hodBinary}_LINKER_FLAGS_DEVELOPMENT "${_hodOptimizedLinkFlags}")
	set(CMAKE_${_hodBinary}_LINKER_FLAGS_SHIPPING "${_hodOptimizedLinkFlags} ${_hodLtoLinkFlags} ${_hodShippingLinkFlags}")
endforeach()
set(CMAKE_STATIC_LINKER_FLAGS_DEBUG "")
set(CMAKE_STATIC_LINKER_FLAGS_DEVELOPMENT "")
set(CMAKE_STATIC_LINKER_FLAGS_SHIPPING "${_hodLtoStaticLinkFlags}")

# The imported libraries (ThirdParty's, built in Release or without a config; the engine's for a project, built in each config): each config
# takes its own, then Release's, then the one without a config. Never another of the engine's: one missing is not found (see HodEngineConfig.cmake)
set(CMAKE_MAP_IMPORTED_CONFIG_DEBUG "Debug;Release;")
set(CMAKE_MAP_IMPORTED_CONFIG_DEVELOPMENT "Development;Release;")
set(CMAKE_MAP_IMPORTED_CONFIG_SHIPPING "Shipping;Release;")

unset(_hodBuildConfigs)
unset(_hodDebugFlags)
unset(_hodOptimizedFlags)
unset(_hodDebugLinkFlags)
unset(_hodOptimizedLinkFlags)
unset(_hodShippingLinkFlags)
unset(_hodLtoFlags)
unset(_hodLtoLinkFlags)
unset(_hodLtoStaticLinkFlags)
unset(_hodLanguage)
unset(_hodBinary)
