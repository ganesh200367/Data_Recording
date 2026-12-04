#pragma once
// On-disk record layouts written by the recorder, tcprecovery and merge.
//
//   data / merge file : [uint64 local_ts][NSE header 8 B][body]   local_ts = ns since 1980, IST wall clock
//   recovery file     :                  [NSE header 8 B][body]
//
// msg_length in the NSE header counts the header itself, so a record's packet is msg_length bytes.
// Body: byte 0 = message type, bytes 1..8 = exchange timestamp (ns since 1980, IST wall clock).

#include <cstddef>
#include <cstdint>
#include <string>

namespace sr {

#pragma pack(push, 1)
struct NseHeader {
    uint16_t msg_length;
    uint16_t stream_id;
    uint32_t seq_no;
};
#pragma pack(pop)
static_assert(sizeof(NseHeader) == 8, "NSE header must be 8 bytes");

constexpr size_t   kLocalTsSize  = 8;
constexpr size_t   kHeaderSize   = sizeof(NseHeader);
constexpr uint16_t kOrderLength  = 38;  // 'N' new, 'M' modify, 'X' cancel
constexpr uint16_t kTradeLength  = 45;  // 'T'
constexpr uint16_t kMaxMsgLength = 1024;

enum class FileKind { Data, Recovery, Merge, Secondary };

inline auto ToString(FileKind kind_) -> const char * {
    switch (kind_) {
    case FileKind::Data: return "data";
    case FileKind::Recovery: return "recovery";
    case FileKind::Merge: return "merge";
    case FileKind::Secondary: return "secondary";
    }
    return "?";
}

// Recovery files carry no local timestamp in front of the packet.
inline auto HasLocalTimestamp(FileKind kind_) -> bool { return kind_ != FileKind::Recovery; }

// "HH:MM:SS.nnnnnnnnn" for a timestamp in ns since 1980-01-01 (IST wall clock).
auto FormatTimeOfDay(uint64_t ns_) -> std::string;
// "YYYYMMDD" of the same timestamp.
auto FormatDate(uint64_t ns_) -> std::string;
// Minute of the day 0..1439.
inline auto MinuteOfDay(uint64_t ns_) -> int { return static_cast<int>((ns_ / 1'000'000'000ULL) % 86400ULL / 60ULL); }

}  // namespace sr
