#ifndef UDPRECEIVER_H
#define UDPRECEIVER_H

#include <sys/socket.h>
#include <sys/uio.h>

#include <atomic>
#include <cstdint>
#include <string>

#include "NsePacket.hpp"
#include "SpscQueue.hpp"
#include "StreamStats.hpp"
#include "Timestamping.hpp"

struct ReceiverOptions {
    TimestampSource timestamp_source{TimestampSource::Hardware};
    int64_t         hw_timestamp_offset_ns{0};  // added to NIC timestamps (e.g. -37e9 if the PHC runs on TAI)
    int             socket_rcvbuf_bytes{64 << 20};
    bool            busy_poll{true};
};

// Producer side: receives packets, stamps them and pushes them into the stream's SPSC queue.
// Does no sequencing and no disk I/O, so it never blocks on the writer.
class UDPReceiver {
  public:
    UDPReceiver(std::string derivative_, std::string multicast_group_, std::string interface_ip_, uint16_t port_,
                uint16_t stream_id_, const ReceiverOptions &options_, SpscQueue<PacketSlot> &queue_,
                StreamStats &stats_);
    ~UDPReceiver();
    UDPReceiver(const UDPReceiver &)            = delete;
    UDPReceiver &operator=(const UDPReceiver &) = delete;

    void SetupSocket();                              // throws std::runtime_error on failure
    void Run(const std::atomic<bool> &stop_flag_);  // receive loop until stop_flag_ is set

  private:
    static constexpr int    kBatch         = 64;
    static constexpr size_t kPacketBufSize = 2048;  // larger than any valid message so truncation is detectable
    static constexpr size_t kControlSize   = 256;

    void HandlePacket(const mmsghdr &msg_, const char *data_);
    auto PickTimestamp(const msghdr &hdr_, bool &from_nic_) -> uint64_t;

    std::string            _m_multicast_group;
    std::string            _m_interface_ip;
    uint16_t               _m_port;
    uint16_t               _m_stream_id;
    std::string            _m_derivative;
    ReceiverOptions        _m_options;
    SpscQueue<PacketSlot> &_m_queue;
    StreamStats           &_m_stats;
    int                    _m_sockfd{-1};
    uint32_t               _m_last_kernel_drop_count{0};
    bool                   _m_checked_hw_clock{false};
    bool                   _m_warned_no_hw{false};
    bool                   _m_queue_full{false};  // currently in a queue-full episode (for logging)

    alignas(64) char _m_packets[kBatch][kPacketBufSize];
    alignas(64) char _m_control[kBatch][kControlSize];
    iovec            _m_iov[kBatch];
    mmsghdr          _m_msgs[kBatch];
};

#endif  // UDPRECEIVER_H
