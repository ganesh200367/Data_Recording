#pragma once

#include <cstdint>
#include <cstring>
#include <chrono>
#include <atomic>
#include <queue>
#include <mutex>
#include <memory>
#include <vector>

namespace aef {
namespace infra {
namespace net {

/**
 * @struct PacketHeader
 * @brief Header structure for recorded packets with timestamp and metadata
 */
struct PacketHeader {
    uint64_t sequence_number;           // Packet sequence number for drop detection
    uint64_t hw_timestamp_ns;           // Hardware timestamp in nanoseconds (TAI)
    uint64_t sw_timestamp_ns;           // Software timestamp in nanoseconds
    uint32_t packet_size;               // Payload size
    uint32_t src_ip;                    // Source IP address
    uint32_t dst_ip;                    // Destination IP address
    uint16_t src_port;                  // Source UDP port
    uint16_t dst_port;                  // Destination UDP port
    uint16_t stream_id;                 // Stream/segment identifier
    uint8_t header_version;             // For future compatibility
    uint8_t reserved;                   // Alignment padding
    
    static constexpr size_t SIZE = 48;  // Fixed header size
};

/**
 * @class RecordingBuffer
 * @brief Lock-free circular buffer for recording UDP packets without drops
 * Uses a pre-allocated ring buffer to minimize latency and memory fragmentation
 */
template <size_t MAX_PACKETS = 100000, size_t MAX_PACKET_SIZE = 2048>
class RecordingBuffer {
private:
    struct BufferedPacket {
        PacketHeader header;
        uint8_t payload[MAX_PACKET_SIZE];
    };

    std::vector<BufferedPacket> ring_buffer_;
    std::atomic<uint64_t> write_index_;  // Write cursor
    std::atomic<uint64_t> read_index_;   // Read cursor
    std::atomic<uint64_t> sequence_num_;
    std::atomic<uint64_t> dropped_packets_;
    std::atomic<uint64_t> total_packets_;
    
    const size_t capacity_;

public:
    RecordingBuffer() 
        : ring_buffer_(MAX_PACKETS),
          write_index_(0),
          read_index_(0),
          sequence_num_(0),
          dropped_packets_(0),
          total_packets_(0),
          capacity_(MAX_PACKETS)
    {
        // Pre-allocate all memory to prevent allocation during recording
    }

    /**
     * @brief Write packet to recording buffer
     * @return true if successful, false if buffer full (packet dropped)
     */
    bool writePacket(
        const uint8_t* payload, 
        uint32_t payload_size,
        uint64_t hw_timestamp_ns,
        uint64_t sw_timestamp_ns,
        uint32_t src_ip,
        uint32_t dst_ip,
        uint16_t src_port,
        uint16_t dst_port,
        uint16_t stream_id);

    /**
     * @brief Read packet from recording buffer
     * @return true if data available, false if buffer empty
     */
    bool readPacket(
        PacketHeader& header,
        uint8_t* payload_out,
        uint32_t& payload_size_out);

    /**
     * @brief Get current buffer statistics
     */
    struct Stats {
        uint64_t total_packets;
        uint64_t dropped_packets;
        uint64_t buffered_packets;
        double fill_percentage;
    };

    Stats getStats() const;
    size_t getCapacity() const { return capacity_; }
    void reset();
};

} // namespace net
} // namespace infra
} // namespace aef
