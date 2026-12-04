cmake_minimum_required(VERSION 3.21)

# Use the vcpkg toolchain when it is installed and none was given on the command line.
# (Must be set before project() to have any effect.)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND EXISTS "/opt/vcpkg/scripts/buildsystems/vcpkg.cmake")
    set(CMAKE_TOOLCHAIN_FILE "/opt/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")
endif()

project(TCP LANGUAGES CXX)

# Use C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add executable from files inside TCP/ directory
add_executable(tcp_recovery
    main.cpp
    src/recovery.cpp
    src/OutputWriter.cpp
)

# Find dependencies (only what the code includes; fmt is used header-only via FMT_HEADER_ONLY in Logger.hpp)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(Threads REQUIRED)

# Link libraries
target_link_libraries(tcp_recovery
    PRIVATE
        nlohmann_json::nlohmann_json
        fmt::fmt-header-only
        Threads::Threads
)

option(TCP_STATIC_BUILD "Link tcp_recovery fully statically" ON)

# zstd for the optional compressed output: CMake package (vcpkg) if available, otherwise the system library.
# The static build needs libzstd.a (libzstd-dev on Ubuntu, libzstd-devel + libzstd-static on RHEL).
find_package(zstd CONFIG QUIET)
if(TARGET zstd::libzstd_static)
    target_link_libraries(tcp_recovery PRIVATE zstd::libzstd_static)
elseif(TARGET zstd::libzstd)
    target_link_libraries(tcp_recovery PRIVATE zstd::libzstd)
else()
    find_path(ZSTD_INCLUDE_DIR zstd.h)
    if(TCP_STATIC_BUILD)
        find_library(ZSTD_LIBRARY NAMES libzstd.a zstd)
    else()
        find_library(ZSTD_LIBRARY NAMES zstd)
    endif()
    if(NOT ZSTD_INCLUDE_DIR OR NOT ZSTD_LIBRARY)
        message(FATAL_ERROR "zstd not found. Install libzstd-dev (Ubuntu) or libzstd-devel + libzstd-static (RHEL), "
                            "or pass -DZSTD_INCLUDE_DIR=... -DZSTD_LIBRARY=.../libzstd.a")
    endif()
    target_include_directories(tcp_recovery PRIVATE ${ZSTD_INCLUDE_DIR})
    target_link_libraries(tcp_recovery PRIVATE ${ZSTD_LIBRARY})
endif()

# Fully static binary so a build from a newer distro also runs on older colo servers
# (avoids "GLIBCXX_3.4.xx / GLIBC_2.xx not found"). Needs static glibc (glibc-static on RHEL).
if(TCP_STATIC_BUILD)
    target_link_options(tcp_recovery PRIVATE -static)
endif()
