# Minimal Integration Example

## Single File Integration

Copy this into your existing receiver to add recording in under 5 minutes:

```cpp
// file: minimal_integration.cpp
// Compile: g++ -std=c++17 -I./include -pthread minimal_integration.cpp -o test

#include "EnhancedPacketRecorder.hpp"
#include <iostream>
#include <chrono>
#include <thread>

using namespace aef::infra::net;

int main() {
    std::cout << "=== UDP Packet Recording System - Minimal Example ===" << std::endl;
    
    // Step 1: Create recorder instance
    auto recorder = std::make_shared<EnhancedPacketRecorder>();
    std::cout << "[1] Recorder instance created" << std::endl;
    
    // Step 2: Start recording (CONFIG DECISION #1)
    std::string recording_dir = "/tmp/recordings";
    if (!recorder->start(recording_dir)) {
        std::cerr << "ERROR: Failed to start recording!" << std::endl;
        return 1;
    }
    std::cout << "[2] Recording started in: " << recording_dir << std::endl;
    
    // Step 3: Simulate recording packets (in real code, this is in handle_payload())
    std::cout << "[3] Simulating packet capture..." << std::endl;
    
    uint16_t stream_id = 1;  // CONFIG DECISION #2
    
    for (int i = 0; i < 100; i++) {
        // Simulate packet data
        uint8_t payload[256];
        memset(payload, 0xAA, 256);
        
        uint32_t src_ip = htonl(0xE1000001);    // 225.0.0.1
        uint32_t dst_ip = htonl(0x0A000001);    // 10.0.0.1
        uint16_t src_port = 5000;
        uint16_t dst_port = 12345;
        
        struct timespec sw_ts, hw_ts;
        clock_gettime(CLOCK_REALTIME, &sw_ts);
        clock_gettime(CLOCK_REALTIME, &hw_ts);
        
        // Record the packet
        recorder->recordPacketComponents(
            payload, 256,
            src_ip, dst_ip, src_port, dst_port,
            stream_id, sw_ts, hw_ts
        );
        
        if ((i + 1) % 20 == 0) {
            std::cout << "  Recorded " << (i + 1) << " packets" << std::endl;
        }
    }
    
    // Step 4: Check stats
    auto stats = recorder->getStats();
    std::cout << "[4] Recording Statistics:" << std::endl;
    std::cout << "    Total packets: " << stats.total_packets << std::endl;
    std::cout << "    Dropped packets: " << stats.dropped_packets << std::endl;
    std::cout << "    Buffer fill: " << stats.fill_percentage << "%" << std::endl;
    
    // Step 5: Stop recording
    recorder->stop();
    std::cout << "[5] Recording stopped" << std::endl;
    
    std::cout << "\n=== Output Files ===" << std::endl;
    std::cout << "Check " << recording_dir << " for:" << std::endl;
    std::cout << "  - packets_YYYYMMDD_HHMMSS.bin (binary data)" << std::endl;
    std::cout << "  - stats_YYYYMMDD_HHMMSS.csv (analytics)" << std::endl;
    std::cout << "  - metadata_YYYYMMDD_HHMMSS.txt (configuration)" << std::endl;
    
    return 0;
}
```

## For Your Existing Code

Replace this in your receiver:

```cpp
// BEFORE: Your existing handle_payload
void YourReceiver::handle_payload(const uint8_t* payload, int size,
                                  uint32_t src_ip, uint32_t dst_ip,
                                  uint16_t src_port, uint16_t dst_port,
                                  const struct timespec& sw_ts,
                                  const struct timespec& hw_ts) {
    // Your code
}

// AFTER: Add recording
void YourReceiver::handle_payload(const uint8_t* payload, int size,
                                  uint32_t src_ip, uint32_t dst_ip,
                                  uint16_t src_port, uint16_t dst_port,
                                  const struct timespec& sw_ts,
                                  const struct timespec& hw_ts) {
    // RECORDING: Add these 3 lines
    uint16_t stream_id = 1;
    m_recorder->recordPacketComponents(payload, size, src_ip, dst_ip,
                                       src_port, dst_port, stream_id, sw_ts, hw_ts);
    
    // Your existing code continues...
}
```

## That's It!

3 lines of code + 2 configuration decisions = full recording system.
