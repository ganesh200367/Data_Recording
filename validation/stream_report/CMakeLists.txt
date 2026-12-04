cmake_minimum_required(VERSION 3.16)
project(stream_report CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
option(SR_STATIC_BUILD "Link statically (for copying the binary to servers); -DSR_STATIC_BUILD=OFF for a dynamic binary" ON)

# ---- web/report.html -> generated C++ source (re-generated whenever the page changes) ----
set(SR_TEMPLATE ${CMAKE_CURRENT_SOURCE_DIR}/web/report.html)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SR_TEMPLATE})
file(READ ${SR_TEMPLATE} SR_TEMPLATE_CONTENT)
set(SR_TEMPLATE_CPP ${CMAKE_CURRENT_BINARY_DIR}/ReportTemplate.cpp)
file(WRITE ${SR_TEMPLATE_CPP}.tmp
  "// Generated from web/report.html by CMake. Do not edit.\n"
  "extern const char *const kReportTemplate;\n"
  "const char *const kReportTemplate = R\"SR_HTML(${SR_TEMPLATE_CONTENT})SR_HTML\";\n")
configure_file(${SR_TEMPLATE_CPP}.tmp ${SR_TEMPLATE_CPP} COPYONLY)

add_executable(stream_report
  src/main.cpp
  src/Reader.cpp
  src/Analyzer.cpp
  src/Report.cpp
  ${SR_TEMPLATE_CPP})
target_include_directories(stream_report PRIVATE include)
target_compile_options(stream_report PRIVATE -Wall -Wextra -O3)

# ---- dependencies ----
find_package(Threads REQUIRED)
target_link_libraries(stream_report PRIVATE Threads::Threads)

find_package(nlohmann_json 3 QUIET)
if(nlohmann_json_FOUND)
  target_link_libraries(stream_report PRIVATE nlohmann_json::nlohmann_json)
elseif(NOT EXISTS /usr/include/nlohmann/json.hpp)
  message(FATAL_ERROR "nlohmann/json.hpp not found (apt install nlohmann-json3-dev / dnf install json-devel)")
endif()

find_package(zstd CONFIG QUIET)
if(TARGET zstd::libzstd_static AND SR_STATIC_BUILD)
  target_link_libraries(stream_report PRIVATE zstd::libzstd_static)
elseif(TARGET zstd::libzstd_shared)
  target_link_libraries(stream_report PRIVATE zstd::libzstd_shared)
else()
  find_path(ZSTD_INCLUDE_DIR zstd.h REQUIRED)
  if(SR_STATIC_BUILD)
    find_library(ZSTD_LIBRARY NAMES libzstd.a zstd REQUIRED)
  else()
    find_library(ZSTD_LIBRARY NAMES zstd REQUIRED)
  endif()
  target_include_directories(stream_report PRIVATE ${ZSTD_INCLUDE_DIR})
  target_link_libraries(stream_report PRIVATE ${ZSTD_LIBRARY})
endif()

# zlib is optional: without it .gz files are decoded through the `gzip` command.
find_package(ZLIB QUIET)
if(ZLIB_FOUND)
  target_compile_definitions(stream_report PRIVATE SR_HAVE_ZLIB)
  target_link_libraries(stream_report PRIVATE ZLIB::ZLIB)
  message(STATUS "stream_report: .gz via zlib")
else()
  message(STATUS "stream_report: zlib headers not found, .gz files are read through the gzip command")
endif()

if(SR_STATIC_BUILD)
  target_link_options(stream_report PRIVATE -static)
endif()
