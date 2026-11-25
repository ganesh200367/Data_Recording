#include <iostream>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <cstring>
#include <thread>
#include <map>
#include <set>
#include <nlohmann/json.hpp>
#include <pcap.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <arpa/inet.h>

using json = nlohmann::json;

// ==================== CONFIGURATION STRUCTURES ====================
struct CaptureConfig {
    std::string mode;           // "live" or "simulation"
    std::string interface;      // Network interface to capture on
    std::string interface_ip;   // IP of listening interface
    std::string bpf_filter;     // BPF filter (e.g., "udp port 12345")
};

struct MulticastTarget {
    std::string ip;
    int port;
    bool exclude;               // If true, exclude this from logging
};

struct LoggingConfig {
    bool log_all_sources;
    bool unique_sources_only;
    int console_summary_interval;
};

struct LiveCaptureConfig {
    std::string log_file_path;
    std::string recording_dir;
    int duration_seconds;
    CaptureConfig capture;
    MulticastTarget target;
    LoggingConfig logging;
};

// Helper function to convert dotted IP string to uint32_t
uint32_t ip_string_to_uint(const std::string& ip_str) {
    uint32_t result = 0;
    int parts[4] = {0};
    sscanf(ip_str.c_str(), "%d.%d.%d.%d", &parts[0], &parts[1], &parts[2], &parts[3]);
    result = (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
    return result;
}

// Helper function to convert IP address from uint32_t to dotted decimal
std::string ip_to_string(uint32_t ip) {
    return std::to_string((ip & 0xFF000000) >> 24) + "." +
           std::to_string((ip & 0x00FF0000) >> 16) + "." +
           std::to_string((ip & 0x0000FF00) >> 8) + "." +
           std::to_string(ip & 0x000000FF);
}

// Function to load configuration from JSON file
LiveCaptureConfig load_config(const std::string& config_file) {
    LiveCaptureConfig config;
    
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
        
        // Load capture settings
        config.capture.mode = j["capture"]["mode"];
        config.capture.interface = j["capture"]["interface"];
        config.capture.interface_ip = j["capture"]["interface_ip"];
        config.capture.bpf_filter = j["capture"]["bpf_filter"];
        
        // Load target multicast settings
        config.target.ip = j["target_multicast"]["ip"];
        config.target.port = j["target_multicast"]["port"];
        config.target.exclude = j["target_multicast"]["exclude"];
        
        // Load logging settings
        config.logging.log_all_sources = j["logging"]["log_all_sources"];
        config.logging.unique_sources_only = j["logging"]["unique_sources_only"];
        config.logging.console_summary_interval = j["logging"]["console_summary_interval"];
        
        std::cout << "[✓] Configuration loaded successfully from: " << config_file << std::endl;
        return config;
        
    } catch (const std::exception& e) {
        std::cerr << "ERROR: Failed to parse config file: " << e.what() << std::endl;
        exit(1);
    }
}

// Data source logger class (simplified - no EnhancedPacketRecorder dependency)
class LiveDataSourceLogger {
private:
    std::ofstream log_file;
    std::ofstream csv_file;
    int packet_count = 0;
    std::map<std::string, int> unique_sources; // Track unique sources
    std::string recording_dir;

public:
    LiveDataSourceLogger(const std::string& log_path, const std::string& rec_dir)
        : log_file(log_path, std::ios::app), recording_dir(rec_dir) {
        
        if (!log_file.is_open()) {
            std::cerr << "ERROR: Failed to open log file: " << log_path << std::endl;
            return;
        }

        // Create CSV file in recording directory
        std::string csv_path = recording_dir + "/captured_sources.csv";
        csv_file.open(csv_path, std::ios::app);
        if (!csv_file.is_open()) {
            std::cerr << "WARNING: Could not create CSV file: " << csv_path << std::endl;
        }

        // Write header to log file
        log_file << "=== LIVE DATA SOURCE CAPTURE SESSION ===" << std::endl;
        log_file << "Session Start Time: " 
                 << std::chrono::system_clock::now().time_since_epoch().count() 
                 << std::endl;
        log_file << "Recording Directory: " << recording_dir << std::endl;
        log_file << std::string(100, '=') << std::endl;
        log_file << std::setw(8) << "PKT_ID"
                 << std::setw(18) << "SRC IP"
                 << std::setw(10) << "SRC PORT"
                 << std::setw(18) << "DST IP"
                 << std::setw(10) << "DST PORT"
                 << std::setw(12) << "PROTOCOL"
                 << std::setw(15) << "PAYLOAD SIZE"
                 << std::setw(25) << "HW TIMESTAMP (ns)"
                 << std::setw(25) << "SW TIMESTAMP (ns)"
                 << std::endl;
        log_file << std::string(141, '-') << std::endl;
        log_file.flush();

        // Write CSV header
        if (csv_file.is_open()) {
            csv_file << "pkt_id,src_ip,src_port,dst_ip,dst_port,protocol,payload_size,hw_timestamp_ns,sw_timestamp_ns" << std::endl;
            csv_file.flush();
        }

        std::cout << "[*] Logger initialized. Log file: " << log_path << std::endl;
        std::cout << "[*] Recording directory: " << recording_dir << std::endl;
    }

    ~LiveDataSourceLogger() {
        if (log_file.is_open()) {
            log_file << std::string(100, '=') << std::endl;
            log_file << "Total packets logged: " << packet_count << std::endl;
            log_file << "Unique sources: " << unique_sources.size() << std::endl;
            log_file << "\n=== UNIQUE SOURCES ===" << std::endl;
            for (const auto& src : unique_sources) {
                log_file << "  " << src.first << " (packets: " << src.second << ")" << std::endl;
            }
            log_file << "Session End Time: "
                     << std::chrono::system_clock::now().time_since_epoch().count()
                     << std::endl;
            log_file.close();
        }
        if (csv_file.is_open()) {
            csv_file.close();
        }
        std::cout << "[*] Logger closed. Total packets: " << packet_count 
                  << " | Unique sources: " << unique_sources.size() << std::endl;
    }

    void log_packet(const std::string& src_ip, uint16_t src_port,
                   const std::string& dst_ip, uint16_t dst_port,
                   const std::string& protocol, size_t payload_size,
                   uint64_t hw_timestamp) {
        
        packet_count++;
        uint64_t sw_timestamp = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        
        std::string source_key = src_ip + ":" + std::to_string(src_port);
        if (unique_sources.find(source_key) == unique_sources.end()) {
            unique_sources[source_key] = 1;
            std::cout << "[NEW SOURCE] " << source_key << " → " << dst_ip << ":" << dst_port 
                      << " | " << protocol << " | " << payload_size << " bytes" << std::endl;
        } else {
            unique_sources[source_key]++;
        }

        // Log to file
        log_file << std::setw(8) << packet_count
                 << std::setw(18) << src_ip
                 << std::setw(10) << src_port
                 << std::setw(18) << dst_ip
                 << std::setw(10) << dst_port
                 << std::setw(12) << protocol
                 << std::setw(15) << payload_size
                 << std::setw(25) << hw_timestamp
                 << std::setw(25) << sw_timestamp
                 << std::endl;

        // Log to CSV
        if (csv_file.is_open()) {
            csv_file << packet_count << "," << src_ip << "," << src_port << "," 
                    << dst_ip << "," << dst_port << "," << protocol << "," 
                    << payload_size << "," << hw_timestamp << "," << sw_timestamp << std::endl;
        }

        // Console summary
        if (packet_count % 1000 == 0) {
            std::cout << "[PKT " << packet_count << "] Captured " << unique_sources.size() 
                      << " unique sources so far..." << std::endl;
        }

        log_file.flush();
        if (csv_file.is_open()) csv_file.flush();
    }

    int get_packet_count() const {
        return packet_count;
    }

    int get_unique_source_count() const {
        return unique_sources.size();
    }
};

// Packet callback for pcap
struct CallbackData {
    LiveDataSourceLogger* logger;
    uint32_t target_ip;
    uint16_t target_port;
    bool exclude_target;
};

void packet_callback(u_char* user_data, const struct pcap_pkthdr* pkthdr,
                    const u_char* packet) {
    CallbackData* data = (CallbackData*)user_data;
    
    // Extract hardware timestamp from pcap header
    // When nanosecond precision is enabled, tv_usec contains nanoseconds (not microseconds)
    // When microsecond precision (default), tv_usec contains microseconds
    uint64_t hw_timestamp_ns;
    if (pkthdr->ts.tv_usec > 1000000) {
        // Nanosecond precision: tv_usec already contains nanoseconds
        hw_timestamp_ns = (pkthdr->ts.tv_sec * 1000000000ULL) + pkthdr->ts.tv_usec;
    } else {
        // Microsecond precision: convert microseconds to nanoseconds
        hw_timestamp_ns = (pkthdr->ts.tv_sec * 1000000000ULL) + (pkthdr->ts.tv_usec * 1000ULL);
    }
    
    // Parse Ethernet header (skip 14 bytes)
    if (pkthdr->len < 34) return; // Too small
    
    const struct ip* ip_header = (const struct ip*)(packet + 14);
    if (ip_header->ip_v != 4) return; // IPv6 or invalid
    
    if (ip_header->ip_p == IPPROTO_UDP) {
        uint16_t ip_header_len = (ip_header->ip_hl) * 4;
        const struct udphdr* udp_header = (const struct udphdr*)(packet + 14 + ip_header_len);
        
        uint32_t src_ip = ip_header->ip_src.s_addr;
        uint32_t dst_ip = ip_header->ip_dst.s_addr;
        uint16_t src_port = ntohs(udp_header->uh_sport);
        uint16_t dst_port = ntohs(udp_header->uh_dport);
        
        // Check if this is the target multicast we want to exclude
        if (data->exclude_target && dst_ip == data->target_ip && dst_port == data->target_port) {
            return; // Skip target multicast
        }
        
        uint16_t udp_length = ntohs(udp_header->uh_ulen);
        uint16_t payload_size = (udp_length > 8) ? (udp_length - 8) : 0;
        
        data->logger->log_packet(
            inet_ntoa(*(struct in_addr*)&src_ip),
            src_port,
            inet_ntoa(*(struct in_addr*)&dst_ip),
            dst_port,
            "UDP",
            payload_size,
            hw_timestamp_ns
        );
    }
}

// Main function
int main(int argc, char* argv[]) {
    std::cout << "=== UDP Live Data Source Capture Logger ===" << std::endl;
    std::cout << "Captures all data sources arriving on the interface" << std::endl << std::endl;

    // Load configuration
    std::string config_file = "data_sources_config.json";
    if (argc > 1) {
        config_file = argv[1];
    }
    
    std::cout << "[*] Loading configuration from: " << config_file << std::endl;
    LiveCaptureConfig config = load_config(config_file);
    
    std::cout << "\n=== CAPTURE CONFIGURATION ===" << std::endl;
    std::cout << "[*] Mode: " << config.capture.mode << std::endl;
    std::cout << "[*] Interface: " << config.capture.interface << std::endl;
    std::cout << "[*] Interface IP: " << config.capture.interface_ip << std::endl;
    std::cout << "[*] BPF Filter: " << config.capture.bpf_filter << std::endl;
    std::cout << "[*] Duration: " << config.duration_seconds << " seconds" << std::endl;
    
    if (config.target.exclude) {
        std::cout << "[*] Excluding target multicast: " << config.target.ip << ":" 
                  << config.target.port << std::endl;
    }
    std::cout << "\n";

    // Initialize logger
    LiveDataSourceLogger logger(config.log_file_path, config.recording_dir);

    std::cout << "[*] Logger ready to capture packets..." << std::endl;

    // Open pcap
    char errbuf[PCAP_ERRBUF_SIZE];
    pcap_t* handle = pcap_open_live(config.capture.interface.c_str(), 65535, 1, 1000, errbuf);
    
    if (handle == NULL) {
        std::cerr << "ERROR: Could not open interface " << config.capture.interface 
                  << ": " << errbuf << std::endl;
        std::cerr << "Try running with: sudo " << argv[0] << std::endl;
        return 1;
    }

    // Enable nanosecond precision for hardware timestamps (if NIC supports it)
    int precision_result = pcap_set_tstamp_precision(handle, PCAP_TSTAMP_PRECISION_NANO);
    
    // Check what precision is actually being used
    int actual_precision = pcap_get_tstamp_precision(handle);
    std::cout << "[*] Hardware timestamp precision:" << std::endl;
    
    if (actual_precision == PCAP_TSTAMP_PRECISION_NANO) {
        std::cout << "    ✓ TRUE NANOSECOND PRECISION (1 ns = 10^-9 sec)" << std::endl;
        std::cout << "    Expected: Timestamps with varying last 3 digits" << std::endl;
    } else if (actual_precision == PCAP_TSTAMP_PRECISION_MICRO) {
        std::cout << "    ⚠ MICROSECOND PRECISION ONLY (1 us = 10^-6 sec)" << std::endl;
        std::cout << "    Expected: Timestamps with last 3 digits = 000" << std::endl;
        std::cout << "    (Because 1 µs × 1000 = 1000 ns, ends in 000)" << std::endl;
    } else {
        std::cout << "    ? UNKNOWN PRECISION" << std::endl;
    }
    
    if (precision_result != 0) {
        std::cout << "    Note: NIC does not support nanosecond precision request (using microseconds as fallback)" << std::endl;
    }

    // Compile and set BPF filter
    struct bpf_program fp;
    if (pcap_compile(handle, &fp, config.capture.bpf_filter.c_str(), 0, PCAP_NETMASK_UNKNOWN) == -1) {
        std::cerr << "ERROR: Could not compile BPF filter: " << pcap_geterr(handle) << std::endl;
        pcap_close(handle);
        return 1;
    }

    if (pcap_setfilter(handle, &fp) == -1) {
        std::cerr << "ERROR: Could not set BPF filter: " << pcap_geterr(handle) << std::endl;
        pcap_close(handle);
        return 1;
    }

    pcap_freecode(&fp);

    std::cout << "[*] Starting packet capture on " << config.capture.interface 
              << " for " << config.duration_seconds << " seconds..." << std::endl;
    std::cout << "[✓] Ready to capture live data sources...\n" << std::endl;

    // Setup callback data
    CallbackData callback_data;
    callback_data.logger = &logger;
    callback_data.target_ip = ip_string_to_uint(config.target.ip);
    callback_data.target_port = config.target.port;
    callback_data.exclude_target = config.target.exclude;

    // Capture packets with timeout
    auto start_time = std::chrono::steady_clock::now();
    auto end_time = start_time + std::chrono::seconds(config.duration_seconds);
    
    while (std::chrono::steady_clock::now() < end_time) {
        int result = pcap_dispatch(handle, 100, packet_callback, (u_char*)&callback_data);
        if (result < 0) {
            std::cerr << "ERROR during packet capture: " << pcap_geterr(handle) << std::endl;
            break;
        }
    }

    pcap_close(handle);

    std::cout << "\n[*] Capture complete!" << std::endl;
    
    std::cout << "\n=== CAPTURE STATISTICS ===" << std::endl;
    std::cout << "[*] Total packets captured: " << logger.get_packet_count() << std::endl;
    std::cout << "[*] Unique sources detected: " << logger.get_unique_source_count() << std::endl;
    
    std::cout << "\n[✓] Log file: " << config.log_file_path << std::endl;
    std::cout << "[✓] CSV file: " << config.recording_dir << "/captured_sources.csv" << std::endl;

    return 0;
}
