
add_executable(nse_feed_recorder "main.cpp" src/FileWriter.cpp src/UDPReceiver.cpp src/Timestamping.cpp)

if(CMAKE_VERSION VERSION_GREATER 3.12)
	set_property(TARGET nse_feed_recorder PROPERTY CXX_STANDARD 20)
endif()

# add all libraries used by the project (WARNING: also set them in vcpkg.json!)
set(PRJ_LIBRARIES
	Threads::Threads
	nlohmann_json::nlohmann_json
)

# Include directories
target_include_directories(nse_feed_recorder PRIVATE include)

# Add vcpkg dependencies (e.g., fmt)
find_package(nlohmann_json CONFIG REQUIRED)

# to enable multithreading and the Threads::Threads dependency
include(FindThreads)

target_link_libraries(nse_feed_recorder PRIVATE ${PRJ_LIBRARIES})

# Fully static binary: carries its own libstdc++/glibc, so a binary built on a new distro also runs on
# older colo servers (otherwise: "GLIBCXX_3.4.xx / GLIBC_2.xx not found"). Needs the static glibc
# archives (libc.a; package glibc-static on RHEL, part of libc6-dev on Ubuntu).
option(NSE_STATIC_BUILD "Link nse_feed_recorder fully statically" ON)
if(NSE_STATIC_BUILD)
	target_link_options(nse_feed_recorder PRIVATE -static)
endif()

# TODO: Add tests and install targets if needed.
add_custom_command(

	# TARGET ${CMAKE_SOURCE_DIR}/build/nse_feed_recorder
	TARGET nse_feed_recorder
	PRE_BUILD
	COMMAND ${CMAKE_COMMAND}
	-DHEADER_DIR:PATH="${CMAKE_SOURCE_DIR}/nse_feed_recorder/include/"
	-DCACHE_DIR:PATH="${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}"
	-DLANGUAGE:STRING="CXX"
	-P "${CMAKE_SOURCE_DIR}/update_build_version.cmake"
)
