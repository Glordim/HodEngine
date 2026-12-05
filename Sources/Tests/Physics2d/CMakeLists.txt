project(TestsPhysics2d)

file(GLOB_RECURSE Srcs
	"${PROJECT_SOURCE_DIR}/*.cpp"
	"${PROJECT_SOURCE_DIR}/*.hpp"
	"${PROJECT_SOURCE_DIR}/*.inl"
	"${PROJECT_SOURCE_DIR}/*.h"
)

file(GLOB_RECURSE Includes
	"${PROJECT_SOURCE_DIR}/*.hpp"
	"${PROJECT_SOURCE_DIR}/*.inl"
	"${PROJECT_SOURCE_DIR}/*.h"
)

assign_source_group(${Srcs}) # for VS

add_executable(TestsPhysics2d ${Srcs} ${Includes})
set_property(TARGET TestsPhysics2d PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")

add_dependencies(TestsPhysics2d Physics2dComponents)

target_include_directories(TestsPhysics2d
	PRIVATE
		"../.."
)

target_link_libraries(TestsPhysics2d
	PRIVATE
		Physics2dComponents
		GTest::gtest
		GTest::gtest_main
)

target_compile_definitions(TestsPhysics2d PUBLIC ${HOD_PLATFORM_DEFINE})

include(GoogleTest)
gtest_discover_tests(TestsPhysics2d)
