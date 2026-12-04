#pragma once

#include <atomic>
#include <cstdint>

// Per-stream counters. Written only by the stream's worker thread, read by the stats printer.
struct StreamStats {
    std::atomic<uint64_t> packets_written{0};
    std::atomic<uint64_t> bytes_written{0};
    std::atomic<uint64_t> gap_events{0};         // number of lines written to the missing log
    std::atomic<uint64_t> missing_sequences{0};  // total sequence numbers covered by those lines
    std::atomic<uint64_t> duplicates{0};         // seq < expected (late / repeated), not written
    std::atomic<uint64_t> bad_packets{0};        // unexpected length / truncated, not written
    std::atomic<uint64_t> hw_timestamps{0};      // packets stamped by the NIC
    std::atomic<uint64_t> fallback_timestamps{0};// packets that needed a software/system stamp
    std::atomic<uint64_t> kernel_drops{0};       // socket buffer overflows reported by the kernel
    std::atomic<uint64_t> write_errors{0};
    std::atomic<uint32_t> last_sequence{0};
    std::atomic<bool>     running{false};
};

// Single-writer increment: avoids a locked RMW instruction on the hot path.
inline void Bump(std::atomic<uint64_t> &counter_, uint64_t by_ = 1) {
    counter_.store(counter_.load(std::memory_order_relaxed) + by_, std::memory_order_relaxed);
}
