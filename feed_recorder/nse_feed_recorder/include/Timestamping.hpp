#pragma once

#include <cstdint>
#include <ctime>
#include <string>

// Where the per-packet "local receive" timestamp comes from.
//   Hardware : NIC stamps the packet on arrival (SO_TIMESTAMPING, raw PHC clock).
//              Falls back to the kernel software stamp for any packet the NIC did not stamp.
//   Software : kernel stamps the packet when the driver hands it to the network stack.
//   System   : clock_gettime(CLOCK_REALTIME) when user space reads the packet (legacy behaviour).
enum class TimestampSource { Hardware, Software, System };

auto ParseTimestampSource(const std::string &value_) -> TimestampSource;
auto ToString(TimestampSource source_) -> const char *;

// Resolve the interface name (e.g. "enp33s0f0") that owns an IPv4 address. Returns "" if none.
auto InterfaceNameForAddress(const std::string &ipv4_) -> std::string;

// Turn on NIC receive hardware timestamping for all packets on an interface (SIOCSHWTSTAMP).
// Keeps the current TX setting so a running ptp4l is not disturbed. Needs CAP_NET_ADMIN.
auto EnableNicRxHardwareTimestamping(const std::string &interface_name_, std::string &error_) -> bool;

// Ask the kernel to attach timestamps (and the socket drop counter) to every received datagram.
auto EnableSocketTimestamping(int sockfd_, TimestampSource source_, std::string &error_) -> bool;

inline auto RealtimeNs() -> int64_t {
    timespec ts{};
    clock_gettime(CLOCK_REALTIME, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec;
}

inline auto MonotonicCoarseNs() -> int64_t {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC_COARSE, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec;
}

// On-disk timestamp format (unchanged from the original recorder, consumed by merge/validators):
// nanoseconds since 1980-01-01 00:00:00, shifted by +05:30 (IST wall-clock).
inline constexpr int64_t kUnixTo1980Ns = 315'532'800LL * 1'000'000'000LL;
inline constexpr int64_t kIstOffsetNs  = (5LL * 3600 + 30 * 60) * 1'000'000'000LL;

inline auto ToRecorderTimestamp(int64_t unix_ns_) -> uint64_t {
    return static_cast<uint64_t>(unix_ns_ - kUnixTo1980Ns + kIstOffsetNs);
}
