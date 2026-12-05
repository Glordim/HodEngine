project(Physics2d LANGUAGES CXX)

CollectSourceFiles(${PROJECT_SOURCE_DIR} Srcs Includes)

assign_source_group(${Srcs}) # for VS

add_library(Physics2d ${LIB_TYPE} ${Srcs} ${Includes})
add_library(HodEngine::Physics2d ALIAS Physics2d)
set_target_properties(Physics2d PROPERTIES
	FOLDER "HodEngine"
)

target_include_directories(Physics2d PUBLIC 
	$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/Sources>
	$<INSTALL_INTERFACE:include>
)
target_precompile_headers(Physics2d PRIVATE $<$<COMPILE_LANGUAGE:CXX>:"${CMAKE_CURRENT_SOURCE_DIR}/Pch.hpp">)

# The base layer of the Physics2d plugin (see HodPlugin.json): the physics engine over Box2D, usable without Game, nothing to start (not a
# runtime module: the components, the world system and the module are Physics2dComponents'). Box2D stays private: never seen in its headers
target_link_libraries(Physics2d
	PUBLIC Core Math
	PRIVATE Box2d::Box2d
)

target_compile_definitions(Physics2d PUBLIC ${HOD_PLATFORM_DEFINE})
if(NOT BUILD_SHARED_LIBS)
	target_compile_definitions(Physics2d PUBLIC HOD_PHYSICS2D_STATIC)
else()
	target_compile_definitions(Physics2d PRIVATE HOD_PHYSICS2D_EXPORT)
endif()

hod_install_lib(Physics2d)
hod_plugin_manifest(Physics2d Physics2d "${CMAKE_CURRENT_SOURCE_DIR}/HodPlugin.json")
