#include <iostream>
#include <fstream>
#include <vector>
#include <map>
#include <iomanip>
#include <cstring>
#include <chrono>
#include "../include/PacketStructures.hpp"

using namespace aef::infra::net;

/**
 * @class OrderProcessor
 * @brief Process order messages and generate statistics
 */
class OrderProcessor {
private:
    std::vector<CompletePacket> packets;
    std::map<uint32_t, int> token_counts;        // Count orders per token
    std::map<char, int> message_type_counts;     // Count message types
    std::map<char, int> order_type_counts;       // Count buy vs sell
    uint64_t total_quantity = 0;
    uint64_t total_value = 0;
    uint32_t sequence_gaps = 0;
    uint32_t last_seq_no = 0;

public:
    /**
     * @brief Load packets from binary file
     */
    bool load_from_binary(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "ERROR: Could not open: " << filename << std::endl;
            return false;
        }
        
        CompletePacket packet;
        while (file.read(reinterpret_cast<char*>(&packet), sizeof(CompletePacket))) {
            packets.push_back(packet);
        }
        
        file.close();
        std::cout << "[✓] Loaded " << packets.size() << " packets from: " << filename << std::endl;
        return true;
    }
    
    /**
     * @brief Process loaded packets and gather statistics
     */
    void process() {
        std::cout << "\n=== PROCESSING PACKETS ===" << std::endl;
        
        if (packets.empty()) {
            std::cout << "No packets to process" << std::endl;
            return;
        }
        
        for (size_t i = 0; i < packets.size(); ++i) {
            const auto& packet = packets[i];
            
            // Validate packet
            if (!PacketParser::validate(packet)) {
                std::cerr << "Warning: Invalid packet at index " << i << std::endl;
                continue;
            }
            
            // Gather statistics
            token_counts[packet.order.token]++;
            message_type_counts[packet.order.messageType]++;
            order_type_counts[packet.order.orderType]++;
            
            total_quantity += packet.order.quantity;
            total_value += (uint64_t)packet.order.price * packet.order.quantity;
            
            // Track last sequence number
            last_seq_no = packet.header.seqNo;
        }
        
        // Analyze sequence gaps
        detect_sequence_gaps();
        
        print_statistics();
    }
    
    /**
     * @brief Print detailed analysis
     */
    void print_statistics() const {
        std::cout << "\n" << std::string(60, '=') << std::endl;
        std::cout << "PACKET PROCESSING STATISTICS" << std::endl;
        std::cout << std::string(60, '=') << std::endl;
        
        std::cout << "\n[PACKET COUNT]" << std::endl;
        std::cout << "  Total packets:        " << packets.size() << std::endl;
        std::cout << "  Sequence gaps:        " << sequence_gaps << std::endl;
        
        std::cout << "\n[MESSAGE TYPES]" << std::endl;
        std::cout << "  New Orders (N):       " << (message_type_counts.count('N') ? message_type_counts.at('N') : 0) << std::endl;
        std::cout << "  Modify Orders (M):    " << (message_type_counts.count('M') ? message_type_counts.at('M') : 0) << std::endl;
        std::cout << "  Cancel Orders (X):    " << (message_type_counts.count('X') ? message_type_counts.at('X') : 0) << std::endl;
        
        std::cout << "\n[ORDER TYPES]" << std::endl;
        std::cout << "  Buy Orders (B):       " << (order_type_counts.count('B') ? order_type_counts.at('B') : 0) << std::endl;
        std::cout << "  Sell Orders (S):      " << (order_type_counts.count('S') ? order_type_counts.at('S') : 0) << std::endl;
        
        std::cout << "\n[VOLUME]" << std::endl;
        std::cout << "  Total quantity:       " << total_quantity << std::endl;
        std::cout << "  Total value (paise):  " << total_value << std::endl;
        std::cout << "  Average price:        " << (packets.size() > 0 ? total_value / packets.size() : 0) << " paise" << std::endl;
        
        std::cout << "\n[TOKENS]" << std::endl;
        std::cout << "  Unique tokens:        " << token_counts.size() << std::endl;
        for (const auto& [token, count] : token_counts) {
            std::cout << "    Token " << std::setw(5) << token << ": " << std::setw(6) << count << " orders" << std::endl;
        }
        
        std::cout << std::string(60, '=') << "\n" << std::endl;
    }
    
    /**
     * @brief Detect and report missing sequence numbers per stream
     */
    void detect_sequence_gaps() {
        std::cout << "\n=== SEQUENCE GAP ANALYSIS ===" << std::endl;
        
        // Group packets by stream_id
        std::map<uint16_t, std::vector<const CompletePacket*>> streams;
        for (const auto& pkt : packets) {
            streams[pkt.header.streamId].push_back(&pkt);
        }
        
        uint32_t total_gaps = 0;
        
        for (const auto& [stream_id, stream_packets] : streams) {
            std::cout << "\n[Stream " << stream_id << "] " << stream_packets.size() << " packets" << std::endl;
            
            uint32_t stream_gaps = 0;
            uint32_t last_seq = 0;
            bool first = true;
            
            for (const auto* pkt : stream_packets) {
                if (!first) {
                    uint32_t expected_seq = last_seq + 1;
                    if (pkt->header.seqNo != expected_seq) {
                        uint32_t gap_start = last_seq + 1;
                        uint32_t gap_end = pkt->header.seqNo - 1;
                        uint32_t gap_count = gap_end - gap_start + 1;
                        stream_gaps += gap_count;
                        total_gaps += gap_count;
                        
                        std::cout << "  GAP: Seq " << gap_start << " -> " << gap_end 
                                  << " (" << gap_count << " missing)" << std::endl;
                    }
                }
                last_seq = pkt->header.seqNo;
                first = false;
            }
            
            if (stream_gaps == 0) {
                std::cout << "  ✓ No gaps detected" << std::endl;
            } else {
                std::cout << "  ✗ Total gaps: " << stream_gaps << " sequences" << std::endl;
            }
        }
        
        std::cout << "\n[SEQUENCE SUMMARY]" << std::endl;
        std::cout << "  Streams: " << streams.size() << std::endl;
        std::cout << "  Missing sequences: " << total_gaps << std::endl;
        if (total_gaps == 0) {
            std::cout << "  ✓ COMPLETE - No packet loss detected!" << std::endl;
        } else {
            std::cout << "  ✗ WARNING - " << total_gaps << " packets appear to be missing" << std::endl;
        }
    }
    
    /**
     * @brief Print sample packets
     */
    void print_sample_packets(size_t count = 5) const {
        std::cout << "\n=== SAMPLE PACKETS ===" << std::endl;
        size_t to_print = std::min(count, packets.size());
        
        for (size_t i = 0; i < to_print; ++i) {
            std::cout << "\n[Packet " << i+1 << "]" << std::endl;
            packets[i].print();
        }
    }
    
    /**
     * @brief Export to CSV for analysis
     */
    bool export_to_csv(const std::string& filename) const {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "ERROR: Could not create: " << filename << std::endl;
            return false;
        }
        
        // Write header
        file << "pkt_id,stream_id,seq_no,msg_type,timestamp,order_id,token,"
             << "order_type,price,quantity" << std::endl;
        
        // Write data
        for (size_t i = 0; i < packets.size(); ++i) {
            const auto& p = packets[i];
            file << i << "," 
                 << p.header.streamId << ","
                 << p.header.seqNo << ","
                 << p.order.messageType << ","
                 << p.order.timestamp << ","
                 << p.order.orderID << ","
                 << p.order.token << ","
                 << p.order.orderType << ","
                 << p.order.price << ","
                 << p.order.quantity << std::endl;
        }
        
        file.close();
        std::cout << "[✓] Exported " << packets.size() << " packets to: " << filename << std::endl;
        return true;
    }
};

// Example: Process packets from binary file
int main(int argc, char* argv[]) {
    std::cout << "=== UDP Packet Order Processor ===" << std::endl;
    std::cout << "Processes order messages from captured UDP packets\n" << std::endl;
    
    // Print structure sizes
    PacketParser::print_sizes();
    std::cout << "\n";
    
    // Example binary file (would be generated from live capture)
    std::string binary_file = "orders.bin";
    std::string csv_output = "orders_analysis.csv";
    
    if (argc > 1) {
        binary_file = argv[1];
    }
    
    std::cout << "[*] Processing file: " << binary_file << std::endl;
    
    OrderProcessor processor;
    
    // Load and process
    if (!processor.load_from_binary(binary_file)) {
        std::cerr << "\nNote: To use this processor:" << std::endl;
        std::cerr << "1. Capture packets using: sudo ./live_source_logger" << std::endl;
        std::cerr << "2. Extract order messages from captured packets" << std::endl;
        std::cerr << "3. Save to binary file (38 bytes per packet)" << std::endl;
        std::cerr << "4. Run: ./order_processor orders.bin" << std::endl;
        return 1;
    }
    
    processor.process();
    processor.print_sample_packets(3);
    processor.export_to_csv(csv_output);
    
    std::cout << "[✓] Analysis complete!" << std::endl;
    std::cout << "[✓] CSV output: " << csv_output << std::endl;
    
    return 0;
}
