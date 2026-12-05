project(Physics2dComponents LANGUAGES CXX)

CollectSourceFiles(${PROJECT_SOURCE_DIR} Srcs Includes)

assign_source_group(${Srcs}) # for VS

add_library(Physics2dComponents ${LIB_TYPE} ${Srcs} ${Includes})
add_library(HodEngine::Physics2dComponents ALIAS Physics2dComponents)
set_target_properties(Physics2dComponents PROPERTIES
	FOLDER "HodEngine"
)

target_include_directories(Physics2dComponents PUBLIC
	$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/Sources>
	$<INSTALL_INTERFACE:include>
)
target_precompile_headers(Physics2dComponents PRIVATE $<$<COMPILE_LANGUAGE:CXX>:"${CMAKE_CURRENT_SOURCE_DIR}/Pch.hpp">)

# The Components layer of the Physics2d plugin (see HodPlugin.json in Physics2d): the only one that knows Game (components, world system, the
# runtime module's entry point), over the Physics2d library that doesn't
target_link_libraries(Physics2dComponents
	PUBLIC Core Math Game Physics2d
)

target_compile_definitions(Physics2dComponents PUBLIC ${HOD_PLATFORM_DEFINE})
if(NOT BUILD_SHARED_LIBS)
	target_compile_definitions(Physics2dComponents PUBLIC HOD_PHYSICS2D_COMPONENTS_STATIC)
else()
	target_compile_definitions(Physics2dComponents PRIVATE HOD_PHYSICS2D_COMPONENTS_EXPORT)
endif()

hod_install_lib(Physics2dComponents)
