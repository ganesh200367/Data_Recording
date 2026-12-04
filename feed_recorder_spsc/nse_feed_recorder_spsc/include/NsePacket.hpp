#pragma once

#include <cstddef>
#include <cstdint>

#pragma pack(push, 1)
struct StreamHeader {
    uint16_t _msglength;  // total message length including this header (38 = order, 45 = trade)
    uint16_t _streamId;
    uint32_t _sequenceNumber;
};
#pragma pack(pop)
static_assert(sizeof(StreamHeader) == 8);

inline constexpr uint16_t kOrderMessageLength = 38;
inline constexpr uint16_t kTradeMessageLength = 45;
inline constexpr size_t   kMaxMessageLength   = 48;  // room for the largest recorded message

// Only order (38) and trade (45) messages are recorded; merge relies on exactly these sizes.
inline auto IsValidMessageLength(uint16_t length_) -> bool {
    return length_ == kOrderMessageLength || length_ == kTradeMessageLength;
}

// One entry in the receiver -> writer SPSC queue. Exactly one cache line, so the producer and the
// consumer never share a line while touching different slots.
struct alignas(64) PacketSlot {
    uint64_t timestamp;  // recorder format (ns since 1980-01-01, IST)
    uint16_t length;     // == header._msglength
    uint8_t  from_nic;   // 1 = NIC hardware stamp, 0 = kernel / system fallback
    uint8_t  reserved[5];
    char     data[kMaxMessageLength];  // raw packet, starts with StreamHeader
};
static_assert(sizeof(PacketSlot) == 64, "PacketSlot must be exactly one cache line");
