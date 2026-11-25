#pragma once

#include <cstdint>
#include <cstring>
#include <iostream>
#include <iomanip>

namespace aef {
namespace infra {
namespace net {

/**
 * @struct StreamHeader
 * @brief Header prepended to each message in the stream
 * Total size: 16 bytes
 */
struct StreamHeader {  // 8 bytes - Local timestamp
    uint16_t msglength;        // 2 bytes - Message length (including header)
    uint16_t streamId;         // 2 bytes - Stream identifier
    uint32_t seqNo;            // 4 bytes - Sequence number
    
    void print() const {
        std::cout << "  StreamHeader:"

                  << " MsgLen=" << msglength
                  << " StreamID=" << streamId
                  << " SeqNo=" << seqNo << std::endl;
    }
} __attribute__((packed));

/**
 * @struct OrderMessage
 * @brief Order message payload (38 bytes typically, but can vary)
 * Calculate total packet size: StreamHeader (16) + OrderMessage payload
 */
struct OrderMessage {
    char messageType;      // 1 byte  - 'N'=New, 'M'=Modify, 'X'=Cancel
    uint64_t timestamp;    // 8 bytes - Time in nanoseconds from 01-Jan-1980 00:00:00
    double orderID;        // 8 bytes - Day unique order reference number
    uint32_t token;        // 4 bytes - Unique contract identifier
    char orderType;        // 1 byte  - 'B'=Buy, 'S'=Sell
    uint32_t price;        // 4 bytes - Price of the order (In Paise)
    uint32_t quantity;     // 4 bytes - Quantity
    
    void print() const {
        std::cout << "  OrderMessage:"
                  << " Type=" << messageType
                  << " TS=" << timestamp
                  << " OrderID=" << orderID
                  << " Token=" << token
                  << " " << (orderType == 'B' ? "BUY" : "SELL")
                  << " Price=" << price
                  << " Qty=" << quantity << std::endl;
    }
} __attribute__((packed));

/**
 * @struct CompletePacket
 * @brief Full packet structure = StreamHeader + OrderMessage
 * Total size: 16 + 30 = 46 bytes (or 38 if different structure)
 */
struct CompletePacket {
    StreamHeader header;
    OrderMessage order;
    
    static constexpr size_t TOTAL_SIZE = sizeof(StreamHeader) + sizeof(OrderMessage);
    
    void print() const {
        std::cout << "=== Complete Packet ===" << std::endl;
        header.print();
        order.print();
    }
};

/**
 * @class PacketParser
 * @brief Parser for extracting and processing stream packets
 */
class PacketParser {
public:
    /**
     * @brief Parse a raw packet buffer into structured data
     * @param buffer Raw packet data
     * @param buffer_size Size of the buffer
     * @return true if parsing successful
     */
    static bool parse(const uint8_t* buffer, size_t buffer_size, CompletePacket& out_packet) {
        if (buffer_size < sizeof(CompletePacket)) {
            std::cerr << "ERROR: Buffer too small. Expected " << sizeof(CompletePacket)
                      << " bytes, got " << buffer_size << std::endl;
            return false;
        }
        
        // Copy memory directly (handles alignment via __attribute__((packed)))
        std::memcpy(&out_packet, buffer, sizeof(CompletePacket));
        return true;
    }
    
    /**
     * @brief Parse just the StreamHeader
     */
    static bool parse_header(const uint8_t* buffer, size_t buffer_size, StreamHeader& out_header) {
        if (buffer_size < sizeof(StreamHeader)) {
            return false;
        }
        std::memcpy(&out_header, buffer, sizeof(StreamHeader));
        return true;
    }
    
    /**
     * @brief Parse just the OrderMessage (offset by header size)
     */
    static bool parse_order(const uint8_t* buffer, size_t buffer_size, OrderMessage& out_order) {
        if (buffer_size < sizeof(StreamHeader) + sizeof(OrderMessage)) {
            return false;
        }
        std::memcpy(&out_order, buffer + sizeof(StreamHeader), sizeof(OrderMessage));
        return true;
    }
    
    /**
     * @brief Get sizes of structures
     */
    static void print_sizes() {
        std::cout << "=== Structure Sizes ===" << std::endl;
        std::cout << "StreamHeader: " << sizeof(StreamHeader) << " bytes" << std::endl;
        std::cout << "OrderMessage: " << sizeof(OrderMessage) << " bytes" << std::endl;
        std::cout << "CompletePacket: " << sizeof(CompletePacket) << " bytes" << std::endl;
    }
    
    /**
     * @brief Validate packet data
     */
    static bool validate(const CompletePacket& packet) {
        // Check if message type is valid
        // if (packet.order.messageType != 'N' && 
        //     packet.order.messageType != 'M' && 
        //     packet.order.messageType != 'X') {
        //     std::cerr << "Invalid message type: " << packet.order.messageType << std::endl;
        //     return false;
        // }
        
        // Check if order type is valid
        // if (packet.order.orderType != 'B' && packet.order.orderType != 'S') {
        //     std::cerr << "Invalid order type: " << packet.order.orderType << std::endl;
        //     return false;
        // }
        
        // Check if sequence number is reasonable
        // if (packet.header.seqNo == 0) {
        //     std::cerr << "Warning: Sequence number is 0" << std::endl;
        // }
        if(sizeof(CompletePacket) != 38) {
            std::cerr << "ERROR: Size mismatch! Expected " << CompletePacket::TOTAL_SIZE 
                      << " bytes, but sizeof(CompletePacket) is " << sizeof(CompletePacket) << " bytes" << std::endl;
            return false;
        }
        // std::cout << "CompletePacket size: " << sizeof(CompletePacket) << std::endl;
        return true;
    }
};

} // namespace net
} // namespace infra
} // namespace aef
