#pragma once
#ifndef FMT_HEADER_ONLY
#define FMT_HEADER_ONLY
#endif
#include <fmt/chrono.h>
#include <fmt/color.h>
#include <fmt/format.h>
#include <fmt/ostream.h>
#include <fmt/printf.h>
#include <fmt/ranges.h>
// #include <fmt/std.h>

#define BUILD_STRING(FORMAT, ...) fmt::format(FORMAT, __VA_ARGS__)
#define PRINT(COLOR, FORMAT, ...) fmt::print(COLOR, FORMAT "\n", __VA_ARGS__)
#define LOG(TYPE, FORMAT, ...)    LOG_##TYPE(FORMAT, __VA_ARGS__)
#define LOG_INFO(FORMAT, ...)     PRINT(fmt::fg(fmt::color::white), FORMAT, __VA_ARGS__)
#define LOG_WARNING(FORMAT, ...)  PRINT(fmt::fg(fmt::color::yellow), FORMAT, __VA_ARGS__)
#define LOG_ERROR(FORMAT, ...)    PRINT(fmt::fg(fmt::color::red), FORMAT, __VA_ARGS__)

#ifdef NDEBUG
#define LOG_DEBUG(FORMAT, ...) PRINT(fmt::fg(fmt::color::blue), FORMAT, __VA_ARGS__)
#else
#define LOG_DEBUG(FORMAT, ...)
#endif
