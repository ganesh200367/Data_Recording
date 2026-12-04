#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string>
#include <type_traits>

// Bounded lock-free single-producer / single-consumer ring.
//
// Producer (receiver thread):  Reserve() -> fill slot -> Commit(), repeat; Publish() once per batch.
// Consumer (writer thread):    Available() -> At(i) for i < n -> Release(n).
//
// Indices are free-running 64-bit counters (never wrap in practice). Each side keeps a cached copy of
// the other side's index so the shared cache line is only read when the cached value says full / empty.
template <typename T>
class SpscQueue {
    static_assert(std::is_trivially_copyable_v<T>, "SpscQueue holds raw slots");

  public:
    explicit SpscQueue(size_t capacity_) : _m_capacity(capacity_), _m_mask(capacity_ - 1) {
        if (capacity_ < 2 || (capacity_ & (capacity_ - 1)) != 0) {
            throw std::invalid_argument("SPSC queue capacity must be a power of two >= 2, got " +
                                        std::to_string(capacity_));
        }
        const size_t bytes = ((capacity_ * sizeof(T)) + kCacheLine - 1) / kCacheLine * kCacheLine;
        _m_slots           = static_cast<T *>(std::aligned_alloc(kCacheLine, bytes));
        if (_m_slots == nullptr) throw std::bad_alloc();
        std::memset(static_cast<void *>(_m_slots), 0, bytes);  // pre-fault: no page faults on the hot path
    }
    ~SpscQueue() { std::free(_m_slots); }
    SpscQueue(const SpscQueue &)            = delete;
    SpscQueue &operator=(const SpscQueue &) = delete;

    // ---- producer side ----

    // Slot to fill next, or nullptr if the queue is full.
    auto Reserve() -> T * {
        if (_m_write - _m_cached_read > _m_mask) {
            _m_cached_read = _m_read_index.load(std::memory_order_acquire);
            if (_m_write - _m_cached_read > _m_mask) return nullptr;
        }
        return &_m_slots[_m_write & _m_mask];
    }
    void Commit() { ++_m_write; }  // the reserved slot is complete
    void Publish() {               // make every committed slot visible to the consumer
        _m_write_index.store(_m_write, std::memory_order_release);
    }

    // ---- consumer side ----

    // Number of slots ready to read.
    auto Available() -> size_t {
        if (_m_cached_write == _m_read) _m_cached_write = _m_write_index.load(std::memory_order_acquire);
        return static_cast<size_t>(_m_cached_write - _m_read);
    }
    [[nodiscard]] auto At(size_t offset_) const -> const T & { return _m_slots[(_m_read + offset_) & _m_mask]; }
    void               Release(size_t count_) {
        _m_read += count_;
        _m_read_index.store(_m_read, std::memory_order_release);
    }

    // ---- any thread (approximate, for stats) ----
    [[nodiscard]] auto SizeApprox() const -> size_t {
        const uint64_t w = _m_write_index.load(std::memory_order_relaxed);
        const uint64_t r = _m_read_index.load(std::memory_order_relaxed);
        return w > r ? static_cast<size_t>(w - r) : 0;
    }
    [[nodiscard]] auto Capacity() const -> size_t { return _m_capacity; }

  private:
    static constexpr size_t kCacheLine = 64;

    // shared, read-mostly
    T     *_m_slots{nullptr};
    size_t _m_capacity;
    size_t _m_mask;

    // producer-owned
    alignas(kCacheLine) std::atomic<uint64_t> _m_write_index{0};
    uint64_t _m_write{0};
    uint64_t _m_cached_read{0};

    // consumer-owned
    alignas(kCacheLine) std::atomic<uint64_t> _m_read_index{0};
    uint64_t _m_read{0};
    uint64_t _m_cached_write{0};

    alignas(kCacheLine) char _m_pad[1]{};  // keep the consumer line away from whatever follows
};
