cmake_minimum_required(VERSION 3.15)
project(merge_zstd)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)

# Specify the vcpkg toolchain file using an absolute path
set(CMAKE_TOOLCHAIN_FILE "/opt/vcpkg_installed/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Fully static binary (no runtime .so dependencies), so it runs on any Linux box as-is.
option(MERGE_STATIC "Link merge as a fully static executable" ON)
if(MERGE_STATIC)
    set(CMAKE_FIND_LIBRARY_SUFFIXES .a)  # prefer static archives (e.g. libzstd.a)
endif()

# Binary keeps the name "merge" so it is a drop-in replacement.
add_executable(merge main.cpp TbtDataProcessor.cpp ZstdFile.cpp)

target_include_directories(merge PRIVATE ${CMAKE_SOURCE_DIR}/include)

if(MERGE_STATIC)
    target_link_options(merge PRIVATE -static)
endif()

find_package(nlohmann_json REQUIRED)
find_package(Threads REQUIRED)
target_link_libraries(merge PRIVATE nlohmann_json::nlohmann_json Threads::Threads)

# Boost was linked by the original project but no source file uses it; link it only if present.
find_package(Boost QUIET)
if(Boost_FOUND)
    target_link_libraries(merge PRIVATE Boost::boost)
endif()

# zstd: CMake package (vcpkg) if available, otherwise the system library (libzstd-dev / libzstd-devel).
find_package(zstd CONFIG QUIET)
if(TARGET zstd::libzstd_static)
    target_link_libraries(merge PRIVATE zstd::libzstd_static)
elseif(TARGET zstd::libzstd)
    target_link_libraries(merge PRIVATE zstd::libzstd)
elseif(TARGET zstd::libzstd_shared)
    target_link_libraries(merge PRIVATE zstd::libzstd_shared)
else()
    find_path(ZSTD_INCLUDE_DIR zstd.h)
    find_library(ZSTD_LIBRARY NAMES zstd)
    if(NOT ZSTD_INCLUDE_DIR OR NOT ZSTD_LIBRARY)
        message(FATAL_ERROR "zstd not found. Install libzstd-dev (Ubuntu) or libzstd-devel (RHEL), "
                            "or pass -DZSTD_INCLUDE_DIR=... -DZSTD_LIBRARY=...")
    endif()
    target_include_directories(merge PRIVATE ${ZSTD_INCLUDE_DIR})
    target_link_libraries(merge PRIVATE ${ZSTD_LIBRARY})
endif()
