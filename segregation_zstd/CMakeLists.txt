cmake_minimum_required(VERSION 3.15)
project(segregation_zstd)

set(CMAKE_CXX_STANDARD 17)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_executable(token_zstd new_token.cpp ZstdFile.cpp)

find_package(nlohmann_json QUIET)
if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(token_zstd PRIVATE nlohmann_json::nlohmann_json)
endif()

# zlib: writes the per-token .gz files
find_package(ZLIB REQUIRED)
target_link_libraries(token_zstd PRIVATE ZLIB::ZLIB)

# zstd: reads the merge .bin.zst input
find_package(zstd CONFIG QUIET)
if(TARGET zstd::libzstd_static)
    target_link_libraries(token_zstd PRIVATE zstd::libzstd_static)
elseif(TARGET zstd::libzstd)
    target_link_libraries(token_zstd PRIVATE zstd::libzstd)
elseif(TARGET zstd::libzstd_shared)
    target_link_libraries(token_zstd PRIVATE zstd::libzstd_shared)
else()
    find_path(ZSTD_INCLUDE_DIR zstd.h)
    find_library(ZSTD_LIBRARY NAMES zstd)
    if(NOT ZSTD_INCLUDE_DIR OR NOT ZSTD_LIBRARY)
        message(FATAL_ERROR "zstd not found. Install libzstd-dev (Ubuntu) or libzstd-devel (RHEL), "
                            "or pass -DZSTD_INCLUDE_DIR=... -DZSTD_LIBRARY=...")
    endif()
    target_include_directories(token_zstd PRIVATE ${ZSTD_INCLUDE_DIR})
    target_link_libraries(token_zstd PRIVATE ${ZSTD_LIBRARY})
endif()
