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

# Fully static binary so a build from a newer distro also runs on older colo servers
# (avoids "GLIBCXX_3.4.xx / GLIBC_2.xx not found"). Needs static glibc (glibc-static on RHEL).
option(TCP_STATIC_BUILD "Link tcp_recovery fully statically" ON)
if(TCP_STATIC_BUILD)
    target_link_options(tcp_recovery PRIVATE -static)
endif()
