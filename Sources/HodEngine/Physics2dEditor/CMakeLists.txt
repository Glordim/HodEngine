project(Physics2dEditor LANGUAGES CXX)

CollectSourceFiles(${PROJECT_SOURCE_DIR} Srcs Includes)

add_library(Physics2dEditor ${LIB_TYPE} ${Srcs} ${Includes})
add_library(HodEngine::Physics2dEditor ALIAS Physics2dEditor)
set_target_properties(Physics2dEditor PROPERTIES
	FOLDER "HodEngine"
)

target_include_directories(Physics2dEditor PUBLIC 
	$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/Sources>
	$<INSTALL_INTERFACE:include>
)
target_precompile_headers(Physics2dEditor PRIVATE $<$<COMPILE_LANGUAGE:CXX>:"${CMAKE_CURRENT_SOURCE_DIR}/Pch.hpp">)

target_link_libraries(Physics2dEditor
	PUBLIC Physics2d Physics2dComponents GameEditor Editor
)

target_compile_definitions(Physics2dEditor
	PUBLIC ${HOD_PLATFORM_DEFINE}
	PRIVATE HOD_PHYSICS2D_EDITOR_EXPORT
)

hod_install_lib(Physics2dEditor)
