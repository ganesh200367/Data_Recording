# Integration Guide: Adding Recording to EXAMcastReceiver

## Overview
This guide shows how to integrate the UDP Recording System into your existing EXAMcastReceiver code with minimal changes.

## Before You Start
- Copy `include/` folder to your project
- Source multicast: 225.0.0.1:5000 (existing)
- Interface: eth0 (your ethernet port)
- Recording directory: `/var/recordings` (create if needed)

## Step-by-Step Integration

### Step 1: Add Include Statement

**File**: Your main receiver class

**Before**:
```cpp
#include "EXAMcastReceiver.hpp"
// ... other includes
```

**After**:
```cpp
#include "EXAMcastReceiver.hpp"
#include "EnhancedPacketRecorder.hpp"  // << ADD THIS
// ... other includes
```

---

### Step 2: Add Recorder Member Variable

**File**: Your receiver class header/implementation

**Before**:
```cpp
class YourReceiverClass {
private:
    uint8_t rx_buffer[4096];
    // ...other members
};
```

**After**:
```cpp
class YourReceiverClass {
private:
    uint8_t rx_buffer[4096];
    std::shared_ptr<aef::infra::net::EnhancedPacketRecorder> packet_recorder;  // << ADD THIS
    // ...other members
};
```

---

### Step 3: Initialize Recorder in Constructor/Startup

**File**: Initialization code

**Before**:
```cpp
YourReceiverClass::YourReceiverClass() {
    // Initialize other components
}
```

**After**:
```cpp
YourReceiverClass::YourReceiverClass() {
    packet_recorder = std::make_shared<aef::infra::net::EnhancedPacketRecorder>();
    
    // Start recording
    if (!packet_recorder->start("/var/recordings")) {
        std::cerr << "Failed to start packet recording!" << std::endl;
    }
}
```

---

### Step 4: Record Packets in handle_payload()

**File**: Your existing packet handler

**Before**:
```cpp
void YourReceiverClass::handle_payload(
    const uint8_t* payload,
    int payload_size,
    uint32_t src_ip,
    uint32_t dst_ip,
    uint16_t src_port,
    uint16_t dst_port,
    const struct timespec& sw_timestamp,
    const struct timespec& hw_timestamp)
{
    // Your existing packet processing logic
    // ...
}
```

**After**:
```cpp
void YourReceiverClass::handle_payload(
    const uint8_t* payload,
    int payload_size,
    uint32_t src_ip,
    uint32_t dst_ip,
    uint16_t src_port,
    uint16_t dst_port,
    const struct timespec& sw_timestamp,
    const struct timespec& hw_timestamp)
{
    // RECORDING: Add these 3 lines
    uint16_t stream_id = 1;  // Your stream identifier
    packet_recorder->recordPacketComponents(payload, payload_size,
        src_ip, dst_ip, src_port, dst_port, stream_id, sw_timestamp, hw_timestamp);
    
    // Your existing packet processing logic continues...
    // ...
}
```

---

### Step 5: Stop Recording on Shutdown

**File**: Destructor or cleanup method

**Before**:
```cpp
YourReceiverClass::~YourReceiverClass() {
    // Cleanup existing resources
}
```

**After**:
```cpp
YourReceiverClass::~YourReceiverClass() {
    // Stop recording
    if (packet_recorder) {
        packet_recorder->stop();
    }
    
    // Cleanup existing resources
}
```

---

## Configuration Decisions

### Decision 1: Recording Directory

Choose where to save recorded files:

```cpp
// Option A: Specific directory (recommended)
packet_recorder->start("/var/recordings");

// Option B: In current directory
packet_recorder->start("./recordings");

// Option C: With custom timestamp
std::string dir = "/var/recordings/session_" + std::to_string(session_id);
packet_recorder->start(dir);
```

**Requirements:**
- Must be a valid absolute or relative path
- Directory must exist or be creatable
- Must have write permissions
- SSD recommended for production

---

### Decision 2: Stream ID

Identify the stream being recorded:

```cpp
// Option A: Single stream (most common)
uint16_t stream_id = 1;
packet_recorder->recordPacketComponents(..., stream_id, ...);

// Option B: Multiple streams (different streams to different recorders)
uint16_t stream_id = incoming_stream_identifier;  // From config file
packet_recorder->recordPacketComponents(..., stream_id, ...);

// Option C: Priority-based
uint16_t stream_id = (is_priority_data) ? 100 : 1;
packet_recorder->recordPacketComponents(..., stream_id, ...);
```

---

## Complete Integration Example

```cpp
// file: MyMarketDataReceiver.cpp
#include "EXAMcastReceiver.hpp"
#include "EnhancedPacketRecorder.hpp"
#include <iostream>
#include <memory>

using namespace aef::infra::net;

class MyMarketDataReceiver {
private:
    EXAMcastReceiver base_receiver;
    std::shared_ptr<EnhancedPacketRecorder> packet_recorder;
    
public:
    MyMarketDataReceiver() {
        // Initialize recorder
        packet_recorder = std::make_shared<EnhancedPacketRecorder>();
        
        if (!packet_recorder->start("/var/recordings")) {
            throw std::runtime_error("Failed to start recording");
        }
        
        std::cout << "Recording started: " 
                  << packet_recorder->getRecordingPath() << std::endl;
    }
    
    ~MyMarketDataReceiver() {
        packet_recorder->stop();
        std::cout << "Recording stopped" << std::endl;
    }
    
    void handle_payload(const uint8_t* payload, int size,
                       uint32_t src_ip, uint32_t dst_ip,
                       uint16_t src_port, uint16_t dst_port,
                       const struct timespec& sw_ts,
                       const struct timespec& hw_ts)
    {
        // Record the packet
        uint16_t stream_id = 1;  // Your stream ID
        packet_recorder->recordPacketComponents(
            payload, size,
            src_ip, dst_ip, src_port, dst_port,
            stream_id, sw_ts, hw_ts
        );
        
        // Your existing processing
        processMarketData(payload, size);
    }
    
    void printStats() {
        auto stats = packet_recorder->getStats();
        std::cout << "Packets recorded: " << stats.total_packets << std::endl;
        std::cout << "Packets dropped: " << stats.dropped_packets << std::endl;
        std::cout << "Buffer fill: " << stats.fill_percentage << "%" << std::endl;
    }
    
private:
    void processMarketData(const uint8_t* data, int size) {
        // Your existing market data processing
    }
};

int main() {
    try {
        MyMarketDataReceiver receiver;
        
        // Run receiver...
        // Periodically check stats
        sleep(10);
        receiver.printStats();
        
        // On shutdown, destructor calls stop()
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
```

---

## Compilation

### With CMake
```cmake
cmake_minimum_required(VERSION 3.10)
project(MyReceiver)

set(CMAKE_CXX_STANDARD 17)

add_executable(my_receiver
    src/MyMarketDataReceiver.cpp
)

target_include_directories(my_receiver PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(my_receiver 
    pthread
    exanic_lib  # If using EXANIC hardware
)
```

### With g++ directly
```bash
g++ -std=c++17 -I./include -pthread \
    src/MyMarketDataReceiver.cpp \
    -o my_receiver \
    -lexanic_lib
```

---

## Verification Checklist

After integration, verify:

- [ ] Code compiles without errors
- [ ] Program starts and doesn't crash
- [ ] Recording directory created with files
- [ ] `stats_*.csv` file contains multiple packets
- [ ] `packets_*.bin` file size matches expected (N × avg_packet_size)
- [ ] `metadata_*.txt` file contains configuration
- [ ] No drops recorded (drop_count == 0 in stats)
- [ ] Timestamps are reasonable (increasing values)

---

## Output Files

Once running, you'll find in `/var/recordings`:

```
/var/recordings/
├── packets_20250309_143215.bin      (Binary packet data)
├── stats_20250309_143215.csv        (Analytics + drop info)
└── metadata_20250309_143215.txt     (Configuration log)
```

### Analyze Results
```bash
# Check drop rate
grep "^[0-9]" stats_*.csv | wc -l

# Find min/max latency
awk -F, '{print $5}' stats_*.csv | sort -n | head -1  # Min
awk -F, '{print $5}' stats_*.csv | sort -n | tail -1  # Max

# Group by stream
awk -F, '{print $9, $1}' stats_*.csv | sort | uniq -c
```

---

## Troubleshooting

### Program crashes on start
```cpp
// Check if path is valid
if (!std::filesystem::exists("/var/recordings")) {
    std::cerr << "Create directory first: mkdir -p /var/recordings" << std::endl;
    return 1;
}
```

### High drop rate
1. Check CPU usage: `top` - recorder shouldn't take >10% extra
2. Check disk speed: `iostat -x 1` - look for iowait > 20%
3. Reduce packet rate or move to faster disk

### Timestamps incorrect
System clock must be synchronized:
```bash
timedatectl show-timesync
ntpdate -u time.nist.gov  # If needed
```

---

## Performance Impact

Typical overhead when recording enabled:

| Metric | Impact | Mitigation |
|--------|--------|-----------|
| CPU | +0.5 cores | Use separate core for async writer |
| Memory | +200 MB | Fixed overhead, one-time |
| Latency | +1-2 µs | Lock-free design minimizes |
| Disk I/O | +100+ MB/s | Use SSD, dedicated spindle |

---

## Next Steps

1. Integrate code following this guide
2. Compile and test locally
3. Run against production feeds
4. Monitor `getStats()` for drops
5. Analyze recorded files after session
6. Adjust configuration (directory, stream_id) as needed

---

*See README.md for complete system documentation*
