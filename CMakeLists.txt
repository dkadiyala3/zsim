cmake_minimum_required(VERSION 3.10)

# setup the project
project(zsim-cmake)

# C++ requirements
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

#set c++ flags
set(CMAKE_CXX_FLAGS "-g -std=c++0x -Wall")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-unknown-pragmas -fomit-frame-pointer")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fno-stack-protector -MMD -DBIGARRAY_MULTIPLIER=1")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DUSING_XED -DTARGET_IA32E -DHOST_IA32E")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -DTARGET_LINUX -fabi-version=2")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -D_GLIBCXX_USE_CXX11_ABI=0")

# Compile external libraries
#add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux")

file(GLOB srcs
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/g_heap/*"
        "${CMAKE_CURRENT_SOURCE_DIR}/g_std/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/libzsim/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/libzsim/*.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/libzsim/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/virt/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/virt/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/virt/*.cpp.in"
        "${CMAKE_CURRENT_SOURCE_DIR}/misc/hooks/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/misc/hooks/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/misc/hooks/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/include/pin/*.H"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/include/pin/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/include/pin/*.PLH"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/launcher/pin/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/sourcer/launcher/pin/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/include/pin/gen/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/include/pin/gen/*.H"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/include/pin/gen/*.TLH"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/include/pin/gen/*.PLH"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/include/pin/gen/*.CVH"
        "${CMAKE_CURRENT_SOURCE_DIR}/pin-2.14-71313-gcc.4.4.7-linux/source/include/pin/gen/*.PH"
        "${CMAKE_CURRENT_SOURCE_DIR}/../herd-sonuma-zsim/herd/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/../herd-sonuma-zsim/herd/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/../herd-sonuma-zsim/herd/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/../herd-sonuma-zsim/mica/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/../herd-sonuma-zsim/mica/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/../herd-sonuma-zsim/rpc_shm/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/../herd-sonuma-zsim/rpc_shm/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/../herd-sonuma-zsim/rpc_shm/*.h"
)


add_executable(zsim-build ${srcs})
target_sources(zsim-build PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/zsim_harness.cpp")

# Link external libraries (adjust target names if different in subprojects)
target_link_libraries(zsim-build PRIVATE)

set_target_properties(zsim-build
        PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../bin/"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../lib/"
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../lib/"
)
