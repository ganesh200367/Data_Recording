#include <iostream>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <cstring>
#include <thread>
#include <sstream>
#include <vector>
#include <map>
#include <nlohmann/json.hpp>
#include "../include/EnhancedPacketRecorder.hpp"

using namespace aef::infra::net;
using json = nlohmann::json;

// ==================== CONFIGURATION STRUCTURES ====================
struct VendorSource {
    std::string name;
    uint32_t src_ip;
    uint16_t src_port;
    uint32_t dst_ip;
    uint16_t dst_port;
    uint16_t stream_id;
};

struct NetworkConfig {
    std::string log_file_path;
    std::string recording_dir;
    int duration_seconds;
    std::string multicast_ip;
    int multicast_port;
    std::vector<std::pair<std::string, std::string>> interfaces; // {name, ip}
    std::vector<VendorSource> vendors;
};

// Helper function to convert dotted IP string to uint32_t
uint32_t ip_string_to_uint(const std::string& ip_str) {
    uint32_t result = 0;
    int parts[4] = {0};
    sscanf(ip_str.c_str(), "%d.%d.%d.%d", &parts[0], &parts[1], &parts[2], &parts[3]);
    result = (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
    return result;
}

// Function to load configuration from JSON file
NetworkConfig load_config(const std::string& config_file) {
    NetworkConfig config;
    
    try {
        std::ifstream file(config_file);
        if (!file.is_open()) {
            std::cerr << "ERROR: Failed to open config file: " << config_file << std::endl;
            exit(1);
        }
        
        json j;
        file >> j;
        file.close();
        
        // Load recording settings
        config.log_file_path = j["recording"]["log_file_path"];
        config.recording_dir = j["recording"]["recording_dir"];
        config.duration_seconds = j["recording"]["duration_seconds"];
        
        // Load multicast settings
        config.multicast_ip = j["multicast"]["ip"];
        config.multicast_port = j["multicast"]["port"];
        
        // Load listening interfaces
        for (const auto& iface : j["listening_interfaces"]) {
            config.interfaces.push_back({
                iface["name"],
                iface["ip"]
            });
        }
        
        // Load vendor sources
        for (const auto& vendor : j["vendors"]) {
            VendorSource vs;
            vs.name = vendor["name"];
            vs.src_ip = ip_string_to_uint(vendor["src_ip"]);
            vs.src_port = vendor["src_port"];
            vs.dst_ip = ip_string_to_uint(config.multicast_ip);
            vs.dst_port = config.multicast_port;
            vs.stream_id = vendor["stream_id"];
            config.vendors.push_back(vs);
        }
        
        std::cout << "[✓] Configuration loaded successfully from: " << config_file << std::endl;
        return config;
        
    } catch (const std::exception& e) {
        std::cerr << "ERROR: Failed to parse config file: " << e.what() << std::endl;
        exit(1);
    }
}
// ==================================================================

// Helper function to convert IP address from uint32_t to dotted decimal
std::string ip_to_string(uint32_t ip) {
    return std::to_string((ip & 0xFF000000) >> 24) + "." +
           std::to_string((ip & 0x00FF0000) >> 16) + "." +
           std::to_string((ip & 0x0000FF00) >> 8) + "." +
           std::to_string(ip & 0x000000FF);
}

// Data source logger class
class DataSourceLogger {
private:
    std::ofstream log_file;
    std::shared_ptr<EnhancedPacketRecorder> recorder;
    int packet_count = 0;

public:
    DataSourceLogger(const std::string& log_path, const std::string& recording_dir)
        : log_file(log_path, std::ios::app) {
        
        // Initialize recorder
        recorder = std::make_shared<EnhancedPacketRecorder>();
        
        if (!log_file.is_open()) {
            std::cerr << "ERROR: Failed to open log file: " << log_path << std::endl;
            return;
        }

        if (!recorder->start(recording_dir)) {
            std::cerr << "ERROR: Failed to start recorder" << std::endl;
            return;
        }

        // Write header to log file
        log_file << "=== DATA SOURCE LOGGING SESSION ===" << std::endl;
        log_file << "Session Start Time: " 
                 << std::chrono::system_clock::now().time_since_epoch().count() 
                 << std::endl;
        log_file << "Recording Directory: " << recording_dir << std::endl;
        log_file << std::string(100, '=') << std::endl;
        log_file << std::setw(5) << "ID"
                 << std::setw(18) << "SRC IP"
                 << std::setw(12) << "SRC PORT"
                 << std::setw(18) << "DST IP"
                 << std::setw(12) << "DST PORT"
                 << std::setw(12) << "STREAM ID"
                 << std::setw(15) << "PAYLOAD SIZE"
                 << std::setw(20) << "HW TIMESTAMP (ns)"
                 << std::setw(20) << "SW TIMESTAMP (ns)"
                 << std::endl;
        log_file << std::string(127, '-') << std::endl;
        log_file.flush();

        std::cout << "[*] Logger initialized. Log file: " << log_path << std::endl;
        std::cout << "[*] Recording directory: " << recording_dir << std::endl;
    }

    ~DataSourceLogger() {
        if (recorder) {
            recorder->stop();
        }
        if (log_file.is_open()) {
            log_file << std::string(100, '=') << std::endl;
            log_file << "Total packets logged: " << packet_count << std::endl;
            log_file << "Session End Time: "
                     << std::chrono::system_clock::now().time_since_epoch().count()
                     << std::endl;
            log_file.close();
        }
        std::cout << "[*] Logger closed. Total packets: " << packet_count << std::endl;
    }

    void log_packet_source(const uint8_t* payload, size_t size,
                          uint32_t src_ip, uint32_t dst_ip,
                          uint16_t src_port, uint16_t dst_port,
                          uint16_t stream_id, uint64_t sw_ts, uint64_t hw_ts) {
        
        packet_count++;

        // Log to file with formatted output
        log_file << std::setw(5) << packet_count
                 << std::setw(18) << ip_to_string(src_ip)
                 << std::setw(12) << src_port
                 << std::setw(18) << ip_to_string(dst_ip)
                 << std::setw(12) << dst_port
                 << std::setw(12) << stream_id
                 << std::setw(15) << size
                 << std::setw(20) << hw_ts
                 << std::setw(20) << sw_ts
                 << std::endl;

        // Console output (sample every 100 packets for brevity)
        if (packet_count % 100 == 0) {
            std::cout << "[PKT " << packet_count << "] "
                      << "SRC: " << ip_to_string(src_ip) << ":" << src_port << " → "
                      << "DST: " << ip_to_string(dst_ip) << ":" << dst_port
                      << " | Stream: " << stream_id
                      << " | Size: " << size << " bytes"
                      << std::endl;
        }

        // Record packet
        if (recorder && recorder->isRecording()) {
            recorder->recordPacketComponents(
                payload, size,
                src_ip, dst_ip, src_port, dst_port,
                stream_id, sw_ts, hw_ts
            );
        }

        log_file.flush();
    }

    bool is_recording() const {
        return recorder && recorder->isRecording();
    }

    auto get_stats() const {
        if (recorder) {
            return recorder->getStats();
        }
        return decltype(recorder->getStats())();
    }
};

// Main test function
int main(int argc, char* argv[]) {
    std::cout << "=== UDP Packet Data Source Logger ===" << std::endl;
    std::cout << "This test logs sources of incoming UDP packets" << std::endl << std::endl;

    // Load configuration from JSON file
    std::string config_file = "data_sources_config.json";
    if (argc > 1) {
        config_file = argv[1];
    }
    
    std::cout << "[*] Loading configuration from: " << config_file << std::endl;
    NetworkConfig config = load_config(config_file);
    
    std::cout << "\n=== NETWORK CONFIGURATION ===" << std::endl;
    std::cout << "[*] Multicast Address: " << config.multicast_ip << ":" << config.multicast_port << std::endl;
    std::cout << "[*] Recording Duration: " << config.duration_seconds << " seconds" << std::endl;
    std::cout << "[*] Log File: " << config.log_file_path << std::endl;
    std::cout << "[*] Recording Directory: " << config.recording_dir << std::endl;
    
    std::cout << "\n[*] Listening Interfaces:" << std::endl;
    for (const auto& iface : config.interfaces) {
        std::cout << "  - " << iface.first << ": " << iface.second << std::endl;
    }
    
    std::cout << "\n[*] Data Sources (" << config.vendors.size() << " vendors):" << std::endl;
    for (const auto& vendor : config.vendors) {
        std::cout << "  - [Stream " << vendor.stream_id << "] " 
                  << ip_to_string(vendor.src_ip) << ":" << vendor.src_port
                  << " | " << vendor.name << std::endl;
    }
    std::cout << std::endl;

    // Initialize logger
    DataSourceLogger logger(config.log_file_path, config.recording_dir);

    if (!logger.is_recording()) {
        std::cerr << "ERROR: Recorder not running" << std::endl;
        return 1;
    }

    std::cout << "\n[*] Simulating incoming UDP packets for " << config.duration_seconds 
              << " seconds..." << std::endl;
    std::cout << "[*] Logging packet sources to: " << config.log_file_path << std::endl << std::endl;

    uint8_t dummy_payload[2048];
    std::memset(dummy_payload, 0xAB, sizeof(dummy_payload));

    auto start_time = std::chrono::steady_clock::now();
    auto end_time = start_time + std::chrono::seconds(config.duration_seconds);
    uint64_t packet_num = 0;

    // Simulate packets from different sources
    while (std::chrono::steady_clock::now() < end_time) {
        size_t source_idx = packet_num % config.vendors.size();
        const auto& vendor = config.vendors[source_idx];

        uint64_t hw_timestamp = std::chrono::system_clock::now().time_since_epoch().count();
        uint64_t sw_timestamp = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        uint16_t payload_size = 256 + (packet_num % 512); // Vary between 256-768 bytes

        logger.log_packet_source(
            dummy_payload, payload_size,
            vendor.src_ip, vendor.dst_ip,
            vendor.src_port, vendor.dst_port,
            vendor.stream_id,
            sw_timestamp, hw_timestamp
        );

        packet_num++;

        // Simulate realistic packet arrival rate (microsecond delays)
        std::this_thread::sleep_for(std::chrono::microseconds(10));
    }

    std::cout << "\n[*] Simulation complete!" << std::endl;
    
    // Print final statistics
    auto stats = logger.get_stats();
    std::cout << "\n=== RECORDER STATISTICS ===" << std::endl;
    std::cout << "[*] Total packets recorded: " << stats.total_packets << std::endl;
    std::cout << "[*] Packets dropped: " << stats.dropped_packets << std::endl;
    std::cout << "[*] Packets buffered: " << stats.buffered_packets << std::endl;
    std::cout << "[*] Buffer fill percentage: " << stats.fill_percentage << "%" << std::endl;

    std::cout << "\n[✓] Log file created: " << config.log_file_path << std::endl;
    std::cout << "[✓] Recordings saved to: " << config.recording_dir << std::endl;

    return 0;
}
