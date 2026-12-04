#include "StreamWriter.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

#include "Timestamping.hpp"

#if defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#define CPU_RELAX() _mm_pause()
#else
#define CPU_RELAX() std::this_thread::yield()
#endif

void StreamWriter::Run() {
    uint64_t peak = 0;

    while (true) {
        size_t available = _m_queue.Available();
        if (available > 0) {
            if (available > peak) {
                peak = available;
                _m_stats.queue_peak.store(peak, std::memory_order_relaxed);
            }
            const size_t count = std::min(available, kMaxBatch);
            for (size_t i = 0; i < count; ++i) {
                const PacketSlot &slot = _m_queue.At(i);
                StreamHeader      header{};
                std::memcpy(&header, slot.data, sizeof(header));
                if (_m_file_writer.WriteMessage(header._sequenceNumber, slot.timestamp, slot.data, slot.length)) {
                    Bump(slot.from_nic != 0 ? _m_stats.hw_timestamps : _m_stats.fallback_timestamps);
                }
            }
            _m_queue.Release(count);
            continue;
        }

        // Queue empty. Receiver sets receiver_done only after its final Publish(), so if it is done and
        // the queue is still empty after re-reading, everything has been consumed.
        if (_m_stats.receiver_done.load(std::memory_order_acquire) && _m_queue.Available() == 0) {
            // Packets the receiver saw but had to drop (queue full) after the last written one.
            _m_file_writer.LogMissingUpTo(_m_stats.max_sequence_seen.load(std::memory_order_relaxed));
            break;
        }

        // Idle: good moment to push buffered data to disk.
        _m_file_writer.FlushIfDue(MonotonicCoarseNs());

        if (_m_options.idle_sleep_us > 0) {
            std::this_thread::sleep_for(std::chrono::microseconds(_m_options.idle_sleep_us));
        } else {
            CPU_RELAX();
        }
    }
    _m_file_writer.Flush();
}
