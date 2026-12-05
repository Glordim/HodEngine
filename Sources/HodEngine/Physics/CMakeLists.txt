project(Physics LANGUAGES CXX)

CollectSourceFiles(${PROJECT_SOURCE_DIR} Srcs Includes)

assign_source_group(${Srcs}) # for VS

add_library(Physics ${LIB_TYPE} ${Srcs} ${Includes})
add_library(HodEngine::Physics ALIAS Physics)
set_target_properties(Physics PROPERTIES
	FOLDER "HodEngine"
)

target_include_directories(Physics PUBLIC 
	$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/Sources>
	$<INSTALL_INTERFACE:include>
)
target_precompile_headers(Physics PRIVATE $<$<COMPILE_LANGUAGE:CXX>:"${CMAKE_CURRENT_SOURCE_DIR}/Pch.hpp">)

# The base layer of the Physics plugin (see HodPlugin.json): the physics engine over Box2D, usable without Game, nothing to start (not a
# runtime module: the components, the world system and the module are PhysicsComponents'). Box2D stays private: never seen in its headers
target_link_libraries(Physics
	PUBLIC Core Math
	PRIVATE Box2d::Box2d
)

target_compile_definitions(Physics PUBLIC ${HOD_PLATFORM_DEFINE})
if(NOT BUILD_SHARED_LIBS)
	target_compile_definitions(Physics PUBLIC HOD_PHYSICS_STATIC)
else()
	target_compile_definitions(Physics PRIVATE HOD_PHYSICS_EXPORT)
endif()

hod_install_lib(Physics)
hod_plugin_manifest(Physics Physics "${CMAKE_CURRENT_SOURCE_DIR}/HodPlugin.json")
