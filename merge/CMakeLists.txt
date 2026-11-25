cmake_minimum_required(VERSION 3.15)
project(merge)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)

# Specify the vcpkg toolchain file using an absolute path
set(CMAKE_TOOLCHAIN_FILE "/opt/vcpkg_installed/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")


# Add the executable
# add_executable(merge merge.cpp)
add_executable(merge main.cpp TbtDataProcessor.cpp)



target_include_directories(merge PRIVATE ${CMAKE_SOURCE_DIR}/include)
# Find and link the required packages
find_package(Boost REQUIRED)
find_package(nlohmann_json REQUIRED)


target_link_libraries(merge PRIVATE Boost::boost nlohmann_json::nlohmann_json)
