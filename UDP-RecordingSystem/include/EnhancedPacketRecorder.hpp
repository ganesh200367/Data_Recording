#pragma once

#include "RecordingBuffer.hpp"
#include "RecordingWriter.hpp"
#include <cstring>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <netinet/ether.h>

namespace aef {
namespace infra {
namespace net {

/**
 * @class EnhancedPacketRecorder
 * @brief Integration layer for recording UDP packets with drop-free guarantees
 * 
 * Usage:
 *   auto recorder = std::make_shared<EnhancedPacketRecorder>();
 *   recorder->start();
 *   
 *   // In receiver's handle_payload():
 *   recorder->recordPacket(payload_ptr, length, rx_ts, hw_ts);
 */
class EnhancedPacketRecorder {
private:
    std::shared_ptr<RecordingBuffer<100000, 2048>> buffer_;
    std::unique_ptr<RecordingWriter> writer_;
    std::atomic<bool> recording_enabled_;

public:
    EnhancedPacketRecorder();

    /**
     * @brief Start recording
     * @param output_dir Directory to save recorded files
     * @return true if successful
     */
    bool start(const std::string& output_dir = "./recordings");

    /**
     * @brief Stop recording
     */
    void stop();

    /**
     * @brief Record a UDP packet from the network
     */
    void recordPacket(
        const void* ethernet_frame,
        int frame_length,
        const timespec& sw_timestamp,
        const timespec& hw_timestamp);

    /**
     * @brief Alternative: Record packet using extracted components
     */
    void recordPacketComponents(
        const uint8_t* payload,
        uint32_t payload_size,
        uint32_t src_ip,
        uint32_t dst_ip,
        uint16_t src_port,
        uint16_t dst_port,
        uint16_t stream_id,
        const timespec& sw_timestamp,
        const timespec& hw_timestamp);

    /**
     * @brief Get recording statistics
     */
    RecordingBuffer<100000, 2048>::Stats getStats() const;

    /**
     * @brief Check if recording is active
     */
    bool isRecording() const;

    /**
     * @brief Get path to recording files
     */
    std::string getRecordingPath() const;
};

} // namespace net
} // namespace infra
} // namespace aef
