cmake_minimum_required(VERSION 3.29)
project(TCP LANGUAGES CXX)

# Make sure vcpkg toolchain is loaded before project()
set(CMAKE_TOOLCHAIN_FILE "/opt/vcpkg/scripts/buildsystems/vcpkg.cmake"
    CACHE STRING "Vcpkg toolchain file")


# Use C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)



# Add executable from files inside TCP/ directory
add_executable(tcp_recovery
    main.cpp
    src/recovery.cpp
)

# Find dependencies
find_package(Boost REQUIRED COMPONENTS system filesystem)
find_package(nlohmann_json REQUIRED)
find_package(log4cxx CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)

# Link libraries
target_link_libraries(tcp_recovery
    PRIVATE
        Boost::system
        Boost::filesystem
        nlohmann_json::nlohmann_json
        log4cxx
        fmt::fmt
)


