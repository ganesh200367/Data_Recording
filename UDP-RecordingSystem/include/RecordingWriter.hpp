#pragma once

#include <string>
#include <memory>
#include <fstream>
#include <thread>
#include <atomic>
#include <ctime>
#include <iomanip>
#include <sstream>
#include "RecordingBuffer.hpp"

namespace aef {
namespace infra {
namespace net {

/**
 * @class RecordingWriter
 * @brief Asynchronous recording writer for UDP data with timestamps
 * Writes buffered packets to file with comprehensive headers for replay analysis
 */
class RecordingWriter {
private:
    std::shared_ptr<RecordingBuffer<100000, 2048>> buffer_;
    std::unique_ptr<std::thread> writer_thread_;
    std::atomic<bool> is_running_;
    std::atomic<bool> should_stop_;
    std::string output_directory_;
    std::ofstream data_file_;
    std::ofstream metadata_file_;
    std::ofstream stats_file_;
    
    static constexpr const char* FILE_MAGIC = "PKTRECORD";
    static constexpr uint32_t FILE_VERSION = 1;

public:
    RecordingWriter(
        std::shared_ptr<RecordingBuffer<100000, 2048>> buffer,
        const std::string& output_directory = "./recordings");

    ~RecordingWriter();

    /**
     * @brief Start asynchronous recording
     */
    bool start();

    /**
     * @brief Stop asynchronous recording
     */
    void stop();

    /**
     * @brief Check if recording is active
     */
    bool isRunning() const;

    /**
     * @brief Get path to current recording files
     */
    std::string getRecordingPath() const;

private:
    void recordingLoop();
    bool initializeFiles();
    void writeFileHeader();
    void writePacketToFile(const PacketHeader& header, const uint8_t* payload, uint32_t payload_size);
    void logStats(uint64_t packets_written);
    void closeFiles();
    uint64_t getNanoTimestamp() const;
    std::string formatTimestamp(uint64_t ns) const;
    std::string formatIPv4(uint32_t ip) const;
};

} // namespace net
} // namespace infra
} // namespace aef
