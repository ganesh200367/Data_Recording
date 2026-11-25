#include <iostream>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <cstring>
#include <thread>
#include <map>
#include <nlohmann/json.hpp>
#include <pcap.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <arpa/inet.h>
#include "../include/PacketStructures.hpp"

using json = nlohmann::json;
using namespace aef::infra::net;

/**
 * @class LiveOrderExtractor
 * @brief Extract and process order messages from live UDP stream
 */
class LiveOrderExtractor {
private:
    std::ofstream order_log;
    std::ofstream order_csv;
    std::ofstream order_bin;  // Binary output for sequence analysis
    int order_count = 0;
    int error_count = 0;
    std::map<uint32_t, int> token_stats;
    std::map<char, int> msg_type_stats;

public:
    LiveOrderExtractor(const std::string& log_path, const std::string& csv_path)
        : order_log(log_path, std::ios::app), order_csv(csv_path, std::ios::app) {
        
        if (!order_log.is_open()) {
            std::cerr << "ERROR: Could not open log: " << log_path << std::endl;
            return;
        }
        
        if (!order_csv.is_open()) {
            std::cerr << "ERROR: Could not open CSV: " << csv_path << std::endl;
            return;
        }
        
        // Open binary file (same directory as CSV)
        size_t last_slash = csv_path.find_last_of("/");
        std::string bin_path = (last_slash != std::string::npos) 
            ? csv_path.substr(0, last_slash) + "/orders.bin" 
            : "orders.bin";
        order_bin.open(bin_path, std::ios::binary | std::ios::app);
        if (!order_bin.is_open()) {
            std::cerr << "WARNING: Could not open binary: " << bin_path << std::endl;
        }
        
        // Write headers
        order_log << "=== ORDER MESSAGE EXTRACTION SESSION ===" << std::endl;
        order_log << "Started: " << std::chrono::system_clock::now().time_since_epoch().count() << std::endl;
        order_log << std::string(100, '=') << std::endl;
        order_log.flush();
        
        order_csv << "order_id,msg_type,timestamp,order_id_field,token,order_type,price,quantity,hw_timestamp_ns" << std::endl;
        order_csv.flush();
        
        std::cout << "[*] Order extractor initialized" << std::endl;
        std::cout << "  Log: " << log_path << std::endl;
        std::cout << "  CSV: " << csv_path << std::endl;
        if (order_bin.is_open()) {
            std::cout << "  BIN: " << (last_slash != std::string::npos ? csv_path.substr(0, last_slash) + "/orders.bin" : "orders.bin") << std::endl;
        }
    }
    
    ~LiveOrderExtractor() {
        if (order_log.is_open()) {
            order_log << std::string(100, '=') << std::endl;
            order_log << "Total orders: " << order_count << std::endl;
            order_log << "Errors: " << error_count << std::endl;
            order_log << "Session end: " << std::chrono::system_clock::now().time_since_epoch().count() << std::endl;
            order_log.close();
        }
        if (order_csv.is_open()) {
            order_csv.close();
        }
        if (order_bin.is_open()) {
            order_bin.close();
        }
        
        std::cout << "\n[EXTRACTION SUMMARY]" << std::endl;
        std::cout << "  Orders processed: " << order_count << std::endl;
        std::cout << "  Errors: " << error_count << std::endl;
        std::cout << "  Unique tokens: " << token_stats.size() << std::endl;
    }
    
    /**
     * @brief Extract order from raw packet data
     */
    bool extract_order(const uint8_t* payload, size_t payload_size,
                      uint32_t src_ip, uint32_t dst_ip, uint16_t dst_port,
                      uint64_t hw_timestamp_ns) {
        
        // Check if payload is large enough to contain order message
        if (payload_size < sizeof(CompletePacket)) {
            return false; // Not an order packet
        }
        
        CompletePacket packet;
        if (!PacketParser::parse(payload, payload_size, packet)) {
            error_count++;
            return false;
        }
        
        // Validate packet
        if (!PacketParser::validate(packet)) {
            error_count++;
            return false;
        }
        
        order_count++;
        
        // Update statistics
        token_stats[packet.order.token]++;
        msg_type_stats[packet.order.messageType]++;
        
        // Log to file
        order_log << "[ORDER " << order_count << "] ";
        order_log << "StreamID=" << packet.header.streamId;
        order_log << " SeqNo=" << packet.header.seqNo;
        order_log << " Type=" << packet.order.messageType;
        order_log << " Token=" << packet.order.token;
        order_log << " " << (packet.order.orderType == 'B' ? "BUY" : "SELL");
        order_log << " Price=" << packet.order.price;
        order_log << " Qty=" << packet.order.quantity << std::endl;
        
        // Log to CSV
        order_csv << order_count << ","
                 << packet.order.messageType << ","
                 << packet.order.timestamp << ","
                 << packet.order.orderID << ","
                 << packet.order.token << ","
                 << packet.order.orderType << ","
                 << packet.order.price << ","
                 << packet.order.quantity << ","
                 << hw_timestamp_ns << std::endl;
        
        // Write to binary file (for sequence gap analysis)
        if (order_bin.is_open()) {
            order_bin.write(reinterpret_cast<const char*>(&packet), sizeof(CompletePacket));
            order_bin.flush();
        }
        
        // Console output (sample every 100) - print full packet structure
        if (order_count % 100 == 0 || order_count <= 5) {
            // std::cout << "\n[ORDER " << order_count << "] - PACKET STRUCTURE:" << std::endl;
            print_packet_structure(packet, hw_timestamp_ns);
        }
        
        order_log.flush();
        order_csv.flush();
        
        return true;
    }
    
    /**
     * @brief Print packet structure for debugging
     */
    void print_packet_structure(const CompletePacket& packet, uint64_t hw_timestamp_ns) const {
        // std::cout << std::hex << std::setfill('0');
        
        // std::cout << "  ========== STREAM HEADER ==========" << std::endl;
        // std::cout << "  Message Length:     " << std::dec << packet.header.msglength << " bytes" << std::endl;
        // std::cout << "  Stream ID:          " << packet.header.streamId << std::endl;
        // std::cout << "  Sequence Number:    " << packet.header.seqNo << std::endl;
        
        // std::cout << "\n  ========== ORDER MESSAGE ==========" << std::endl;
        // std::cout << "  Message Type:       '" << packet.order.messageType << "' "
        //          << (packet.order.messageType == 'N' ? "(NEW)" :
        //              packet.order.messageType == 'M' ? "(MODIFY)" :
        //              packet.order.messageType == 'X' ? "(CANCEL)" : "(UNKNOWN)") << std::endl;
        // std::cout << "  Timestamp (ns):     " << std::dec << packet.order.timestamp << std::endl;
        // std::cout << "  Order ID:           " << std::fixed << std::setprecision(0) << packet.order.orderID << std::endl;
        // std::cout << "  Token:              " << (uint32_t)packet.order.token << std::endl;
        // std::cout << "  Order Type:         '" << packet.order.orderType << "' "
        //          << (packet.order.orderType == 'B' ? "(BUY)" :
        //              packet.order.orderType == 'S' ? "(SELL)" : "(UNKNOWN)") << std::endl;
        // std::cout << "  Price (Paise):      " << packet.order.price << std::endl;
        // std::cout << "  Quantity:           " << packet.order.quantity << std::endl;
        
        // std::cout << "\n  ========== HARDWARE TIMESTAMP ==========" << std::endl;
        // std::cout << "  HW Timestamp (ns):  " << hw_timestamp_ns << std::endl;
        
        // std::cout << "\n  ========== PACKET BYTES (HEX) ==========" << std::endl;

        // const uint8_t* bytes = (const uint8_t*)&packet;
        // for (size_t i = 0; i < sizeof(CompletePacket); i += 16) {
        //     std::cout << "  0x" << std::setw(4) << i << ": ";
        //     // for (size_t j = i; j < i + 16 && j < sizeof(CompletePacket); ++j) {
        //     //     std::cout << std::setw(2) << (unsigned)bytes[j] << " ";
        //     // }
        //     // std::cout << std::endl;
        // }
        // std::cout << std::dec << std::setfill(' ') << std::endl;
    }

    void print_stats() const {
        std::cout << "\n=== EXTRACTION STATISTICS ===" << std::endl;
        std::cout << "Message Types:" << std::endl;
        for (const auto& [type, count] : msg_type_stats) {
            std::string type_name;
            if (type == 'N') type_name = "New";
            else if (type == 'M') type_name = "Modify";
            else if (type == 'X') type_name = "Cancel";
            std::cout << "  " << type_name << " (" << type << "): " << count << std::endl;
        }
        
        std::cout << "\nToken Distribution:" << std::endl;
        for (const auto& [token, count] : token_stats) {
            std::cout << "  Token " << token << ": " << count << " orders" << std::endl;
        }
    }
};

// Packet callback data structure
struct OrderCallbackData {
    LiveOrderExtractor* extractor;
    uint32_t target_ip;
    uint16_t target_port;
    bool filter_enabled;
};

/**
 * Callback function for pcap
 */
void order_packet_callback(u_char* user_data, const struct pcap_pkthdr* pkthdr,
                          const u_char* packet) {
    OrderCallbackData* data = (OrderCallbackData*)user_data;
    
    // Skip if packet too small for Ethernet + IP + UDP
    if (pkthdr->len < 42) return;
    
    // Parse Ethernet header (skip 14 bytes)
    const struct ip* ip_header = (const struct ip*)(packet + 14);
    if (ip_header->ip_v != 4) return;
    
    if (ip_header->ip_p == IPPROTO_UDP) {
        uint16_t ip_header_len = (ip_header->ip_hl) * 4;
        const struct udphdr* udp_header = (const struct udphdr*)(packet + 14 + ip_header_len);
        
        uint32_t dst_ip = ip_header->ip_dst.s_addr;
        uint16_t dst_port = ntohs(udp_header->uh_dport);
        
        // Filter by target multicast if enabled
        if (data->filter_enabled && (dst_ip != data->target_ip || dst_port != data->target_port)) {
            return;
        }
        
        // Calculate UDP payload offset
        uint16_t udp_length = ntohs(udp_header->uh_ulen);
        const uint8_t* udp_payload = (packet + 14 + ip_header_len + 8);
        uint16_t payload_size = (udp_length > 8) ? (udp_length - 8) : 0;
        
        // Extract hardware timestamp from libpcap header (with nanosecond precision)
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
        
        // Try to extract order message
        data->extractor->extract_order(
            udp_payload, payload_size,
            ip_header->ip_src.s_addr,
            dst_ip, dst_port,
            hw_timestamp_ns
        );
    }
}

int main(int argc, char* argv[]) {
    std::cout << "=== LIVE ORDER MESSAGE EXTRACTOR ===" << std::endl;
    std::cout << "Extracts and processes order messages from UDP packets\n" << std::endl;
    
    // Print structure info
    PacketParser::print_sizes();
    
    // Configuration defaults
    std::string interface = "enp1s0";
    std::string order_log = "/home/kganesh/exanic/logs/orders.log";
    std::string order_csv = "/home/kganesh/exanic/logs/orders.csv";
    int duration = 3600;
    
    // Check if first argument is a config file
    std::string config_file = "data_sources_config.json";
    if (argc > 1 && std::string(argv[1]).find(".json") != std::string::npos) {
        config_file = argv[1];
        
        // Load from config file
        try {
            std::ifstream file(config_file);
            if (file.is_open()) {
                json j;
                file >> j;
                file.close();
                
                interface = j["capture"]["interface"];
                duration = j["recording"]["duration_seconds"];
                order_log = j["recording"]["log_file_path"].get<std::string>() + ".orders";
                order_csv = j["recording"]["recording_dir"].get<std::string>() + "/orders.csv";
                
                std::cout << "[*] Loaded config from: " << config_file << std::endl;
            }
        } catch (const std::exception& e) {
            std::cerr << "WARNING: Could not parse config file: " << e.what() << std::endl;
        }
    } else {
        // Use command-line arguments (legacy mode)
        if (argc > 1) {
            interface = argv[1];
        }
        if (argc > 2) {
            order_log = argv[2];
        }
        if (argc > 3) {
            duration = std::atoi(argv[3]);
        }
    }
    
    std::cout << "[*] Configuration:" << std::endl;
    std::cout << "  Interface: " << interface << std::endl;
    std::cout << "  Duration: " << duration << " seconds" << std::endl;
    std::cout << "  Log file: " << order_log << std::endl;
    std::cout << "  CSV file: " << order_csv << "\n" << std::endl;
    
    // Prepare binary file path
    size_t last_slash = order_csv.find_last_of("/");
    std::string bin_file = (last_slash != std::string::npos) 
        ? order_csv.substr(0, last_slash) + "/orders.bin" 
        : "orders.bin";
    
    // Initialize extractor
    LiveOrderExtractor extractor(order_log, order_csv);
    
    // Open network interface
    char errbuf[PCAP_ERRBUF_SIZE];
    pcap_t* handle = pcap_open_live(interface.c_str(), 65535, 1, 1000, errbuf);
    
    if (handle == NULL) {
        std::cerr << "ERROR: Could not open " << interface << ": " << errbuf << std::endl;
        std::cerr << "Try: sudo " << argv[0] << std::endl;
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
    
    // Compile filter: capture all UDP (will check payload size later)
    struct bpf_program fp;
    std::string filter = "udp";
    if (pcap_compile(handle, &fp, filter.c_str(), 0, PCAP_NETMASK_UNKNOWN) == -1) {
        std::cerr << "ERROR: Could not compile filter: " << pcap_geterr(handle) << std::endl;
        pcap_close(handle);
        return 1;
    }
    
    if (pcap_setfilter(handle, &fp) == -1) {
        std::cerr << "ERROR: Could not set filter: " << pcap_geterr(handle) << std::endl;
        pcap_close(handle);
        return 1;
    }
    
    pcap_freecode(&fp);
    
    std::cout << "[✓] Listening on " << interface << " for " << duration << " seconds..." << std::endl;
    std::cout << "[*] Waiting for order packets (expecting 38+ byte payloads)...\n" << std::endl;
    
    // Setup callback
    OrderCallbackData callback_data;
    callback_data.extractor = &extractor;
    callback_data.target_ip = 0;      // Accept all IPs
    callback_data.target_port = 0;    // Accept all ports
    callback_data.filter_enabled = false;
    
    // Capture for specified duration
    auto start = std::chrono::steady_clock::now();
    auto end = start + std::chrono::seconds(duration);
    
    while (std::chrono::steady_clock::now() < end) {
        int result = pcap_dispatch(handle, 100, order_packet_callback, (u_char*)&callback_data);
        if (result < 0) {
            std::cerr << "ERROR: " << pcap_geterr(handle) << std::endl;
            break;
        }
    }
    
    pcap_close(handle);
    
    std::cout << "\n[*] Capture complete!" << std::endl;
    // extractor.print_stats();
    
    std::cout << "\n[✓] Output files generated:" << std::endl;
    std::cout << "  Log:    " << order_log << std::endl;
    std::cout << "  CSV:    " << order_csv << std::endl;
    std::cout << "  Binary: " << bin_file << std::endl;
    std::cout << "\n[*] For sequence gap analysis, run:" << std::endl;
    std::cout << "  ./order_processor " << bin_file << std::endl;
    
    return 0;
}
