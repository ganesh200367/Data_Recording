add_executable(nse_feed_recorder_spsc
	main.cpp
	src/FileWriter.cpp
	src/StreamWriter.cpp
	src/Timestamping.cpp
	src/UDPReceiver.cpp
)

target_include_directories(nse_feed_recorder_spsc PRIVATE include)

# nlohmann_json: CMake package (vcpkg / distro) if available, otherwise the header from the system include path.
find_package(nlohmann_json CONFIG QUIET)
find_package(Threads REQUIRED)
target_link_libraries(nse_feed_recorder_spsc PRIVATE Threads::Threads)
if(nlohmann_json_FOUND)
	target_link_libraries(nse_feed_recorder_spsc PRIVATE nlohmann_json::nlohmann_json)
else()
	find_path(NLOHMANN_JSON_INCLUDE_DIR nlohmann/json.hpp REQUIRED)
	target_include_directories(nse_feed_recorder_spsc PRIVATE ${NLOHMANN_JSON_INCLUDE_DIR})
endif()

# Fully static binary: carries its own libstdc++/glibc, so a binary built on a new distro also runs on
# older colo servers. Needs the static glibc archives (glibc-static on RHEL, part of libc6-dev on Ubuntu).
option(NSE_STATIC_BUILD "Link nse_feed_recorder_spsc fully statically" ON)

# zstd for optional compressed output: CMake package (vcpkg) if available, otherwise the system library.
# The static build needs libzstd.a (libzstd-dev on Ubuntu, libzstd-devel + libzstd-static on RHEL).
find_package(zstd CONFIG QUIET)
if(TARGET zstd::libzstd_static)
	target_link_libraries(nse_feed_recorder_spsc PRIVATE zstd::libzstd_static)
elseif(TARGET zstd::libzstd)
	target_link_libraries(nse_feed_recorder_spsc PRIVATE zstd::libzstd)
else()
	find_path(ZSTD_INCLUDE_DIR zstd.h)
	if(NSE_STATIC_BUILD)
		find_library(ZSTD_LIBRARY NAMES libzstd.a zstd)
	else()
		find_library(ZSTD_LIBRARY NAMES zstd)
	endif()
	if(NOT ZSTD_INCLUDE_DIR OR NOT ZSTD_LIBRARY)
		message(FATAL_ERROR "zstd not found. Install libzstd-dev (Ubuntu) or libzstd-devel + libzstd-static (RHEL), "
		                    "or pass -DZSTD_INCLUDE_DIR=... -DZSTD_LIBRARY=.../libzstd.a")
	endif()
	target_include_directories(nse_feed_recorder_spsc PRIVATE ${ZSTD_INCLUDE_DIR})
	target_link_libraries(nse_feed_recorder_spsc PRIVATE ${ZSTD_LIBRARY})
endif()

if(NSE_STATIC_BUILD)
	target_link_options(nse_feed_recorder_spsc PRIVATE -static)
endif()

add_custom_command(
	TARGET nse_feed_recorder_spsc
	PRE_BUILD
	COMMAND ${CMAKE_COMMAND}
	-DHEADER_DIR:PATH="${CMAKE_SOURCE_DIR}/nse_feed_recorder_spsc/include/"
	-DCACHE_DIR:PATH="${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}"
	-DLANGUAGE:STRING="CXX"
	-P "${CMAKE_SOURCE_DIR}/update_build_version.cmake"
)
