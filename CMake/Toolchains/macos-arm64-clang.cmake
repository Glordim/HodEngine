get_filename_component(_toolchaineName ${CMAKE_CURRENT_LIST_FILE} NAME_WE)
message(STATUS "Using HodEngine ${_toolchaineName} toolchain")

set(CMAKE_C_COMPILER "clang" CACHE STRING "Clang C compiler")
set(CMAKE_CXX_COMPILER "clang++" CACHE STRING "Clang C++ compiler")
# The flags of each config (Debug, Development, Shipping): CMake/BuildConfigs.cmake

set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target platform" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET 14 CACHE STRING "OSX Target" FORCE)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic -Werror")

set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fobjc-arc")

set(CMAKE_POSITION_INDEPENDENT_CODE ON)
