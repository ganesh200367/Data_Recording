#pragma once

#include "FileWriter.hpp"
#include "NsePacket.hpp"
#include "SpscQueue.hpp"
#include "StreamStats.hpp"

struct WriterOptions {
    int idle_sleep_us{50};  // sleep when the queue is empty; 0 = spin (lowest latency, burns the core)
};

// Consumer side: drains the stream's SPSC queue in arrival order and feeds FileWriter, which does the
// in-order sequencing (gap -> missing log, late/duplicate -> ignored) and the buffered disk writes.
// Run() returns after the receiver has finished and every queued packet has been written and flushed.
class StreamWriter {
  public:
    StreamWriter(SpscQueue<PacketSlot> &queue_, FileWriter &file_writer_, StreamStats &stats_,
                 const WriterOptions &options_)
        : _m_queue(queue_), _m_file_writer(file_writer_), _m_stats(stats_), _m_options(options_) {}

    void Run();

  private:
    static constexpr size_t kMaxBatch = 1024;  // release slots back to the receiver at least this often

    SpscQueue<PacketSlot> &_m_queue;
    FileWriter            &_m_file_writer;
    StreamStats           &_m_stats;
    WriterOptions          _m_options;
};
