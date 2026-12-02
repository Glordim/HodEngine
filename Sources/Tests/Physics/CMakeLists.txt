project(TestsPhysics)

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

add_executable(TestsPhysics ${Srcs} ${Includes})
set_property(TARGET TestsPhysics PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")

add_dependencies(TestsPhysics PhysicsComponents)

target_include_directories(TestsPhysics
	PRIVATE
		"../.."
)

target_link_libraries(TestsPhysics
	PRIVATE
		PhysicsComponents
		GTest::gtest
		GTest::gtest_main
)

target_compile_definitions(TestsPhysics PUBLIC ${HOD_PLATFORM_DEFINE})

include(GoogleTest)
gtest_discover_tests(TestsPhysics)
