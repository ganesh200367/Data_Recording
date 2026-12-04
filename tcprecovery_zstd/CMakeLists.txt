cmake_minimum_required(VERSION 3.21)

# Top-level project so the usual "mkdir build && cd build && cmake .. && make" works from tcprecovery/.

# Use the vcpkg toolchain when it is installed and none was given on the command line.
# (Must be set before project() to have any effect.)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND EXISTS "/opt/vcpkg/scripts/buildsystems/vcpkg.cmake")
    set(CMAKE_TOOLCHAIN_FILE "/opt/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")
endif()

project(tcp_recovery_zstd_project LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Put the binary directly in build/ (build/tcp_recovery).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

add_subdirectory(TCP)
