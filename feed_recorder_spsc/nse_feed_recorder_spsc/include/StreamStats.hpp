#pragma once

#include <atomic>
#include <cstdint>

// Per-stream counters. Every counter has exactly one writing thread (marked R = receiver, W = writer);
// the stats printer only reads them.
struct StreamStats {
    // writer thread
    std::atomic<uint64_t> packets_written{0};      // W
    std::atomic<uint64_t> bytes_written{0};        // W
    std::atomic<uint64_t> gap_events{0};           // W  lines written to the missing log
    std::atomic<uint64_t> missing_sequences{0};    // W  sequence numbers covered by those lines
    std::atomic<uint64_t> duplicates{0};           // W  seq < expected (late / repeated), not written
    std::atomic<uint64_t> hw_timestamps{0};        // W  written packets stamped by the NIC
    std::atomic<uint64_t> fallback_timestamps{0};  // W  written packets with a software/system stamp
    std::atomic<uint64_t> write_errors{0};         // W
    std::atomic<uint64_t> queue_peak{0};           // W  highest queue depth seen by the writer
    std::atomic<uint32_t> last_sequence{0};        // W
    std::atomic<bool>     writer_running{false};   // W

    // receiver thread
    std::atomic<uint64_t> packets_received{0};     // R  valid packets handed to the queue
    std::atomic<uint64_t> bad_packets{0};          // R  unexpected length / truncated, not written
    std::atomic<uint64_t> kernel_drops{0};         // R  socket buffer overflows reported by the kernel
    std::atomic<uint64_t> queue_drops{0};          // R  SPSC queue full (writer too slow), not written
    std::atomic<uint32_t> max_sequence_seen{0};    // R  highest valid seq received (incl. queue drops)
    std::atomic<bool>     receiver_running{false}; // R
    std::atomic<bool>     receiver_done{false};    // R  set (release) after the last Publish()
};

// Single-writer increment: avoids a locked RMW instruction on the hot path.
inline void Bump(std::atomic<uint64_t> &counter_, uint64_t by_ = 1) {
    counter_.store(counter_.load(std::memory_order_relaxed) + by_, std::memory_order_relaxed);
}
