project(TestsGame)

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

add_executable(TestsGame ${Srcs} ${Includes})
set_property(TARGET TestsGame PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")

target_include_directories(TestsGame
	PRIVATE
		"../.."
)

target_link_libraries(TestsGame
	PRIVATE
		Game
		GTest::gtest
		GTest::gtest_main
)

target_compile_definitions(TestsGame PUBLIC ${HOD_PLATFORM_DEFINE})

# Loaded, not linked, by the ModuleHost tests (RuntimeModuleTests.cpp)
add_dependencies(TestsGame Physics2dComponents)

include(GoogleTest)
gtest_discover_tests(TestsGame)
