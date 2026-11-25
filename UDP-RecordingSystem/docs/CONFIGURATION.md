# Configuration Reference

## Environment Setup

### Disk Space Calculation

For different traffic rates:

```
Formula: Disk/sec = Packets/sec × (Header 48B + Payload Avg)
         + CSV overhead ~10%
         + Metadata ~1MB/session
```

**Examples:**

| Packets/sec | Payload Size | Disk/hour | SSD size |
|-------------|--------------|-----------|----------|
| 10K | 256 B | 0.94 GB | 100 GB |
| 100K | 256 B | 9.4 GB | 500 GB |
| 1M | 256 B | 94 GB | 2 TB |
| 10K | 1024 B | 3.68 GB | 500 GB |

**Recommendation:** At least 2× calculated size for safety.

---

### System Configuration

```bash
# Create recording directory
sudo mkdir -p /var/recordings
sudo chown $USER:$USER /var/recordings
sudo chmod 755 /var/recordings

# For fast disk I/O, mount SSD with appropriate options
sudo mount -o noatime,nodiratime /dev/sda1 /var/recordings

# Check available space
df -h /var/recordings

# Monitor during recording
iostat -x 1 /var/recordings
```

---

## Program Configuration Parameters

### Constructor / start()

```cpp
// Recording directory - DECISION #1
std::string recording_directory = "/var/recordings";
recorder->start(recording_directory);

// Must be:
// - Writable by process user
// - Sufficient free space
// - On fast storage (SSD preferred)
```

### recordPacketComponents()

```cpp
// Stream ID - DECISION #2
uint16_t stream_id = 1;

recorder->recordPacketComponents(
    const uint8_t* payload,       // UDP payload pointer
    uint32_t payload_size,        // Payload length (0-2048)
    uint32_t src_ip,              // Source IP, network byte order
    uint32_t dst_ip,              // Dest IP, network byte order
    uint16_t src_port,            // Source UDP port
    uint16_t dst_port,            // Dest UDP port
    uint16_t stream_id,           // Your stream identifier
    const timespec& sw_timestamp, // Software timestamp from kernel
    const timespec& hw_timestamp  // Hardware timestamp from adapter
);
```

### Template Parameters

```cpp
// In RecordingBuffer.hpp header, if customizing:
RecordingBuffer<
    100000,      // MAX_PACKETS - increase if dropping packets
    2048         // MAX_PACKET_SIZE - adjust for your MTU
>

// Memory used = MAX_PACKETS × (48 + MAX_PACKET_SIZE)
// Default: 100000 × (48 + 2048) = 200 MB
```

---

## Buffer Configuration

### Sizing the Buffer

If experiencing drops:

```cpp
// Increase MAX_PACKETS in template
RecordingBuffer<200000, 2048>  // Double the buffer
// Memory: 200000 × 2096 = 419 MB

// Or reduce MAX_PACKET_SIZE if you know MTU
RecordingBuffer<100000, 1500>  // Standard Ethernet MTU
// Memory: 100000 × 1548 = 155 MB
```

**How to detect drops:**
```cpp
auto stats = recorder->getStats();
if (stats.dropped_packets > 0) {
    std::cerr << "Dropped " << stats.dropped_packets << " packets!" << std::endl;
}
```

---

## File Naming

Files created with automatic timestamps:

```
packets_YYYYMMDD_HHMMSS.bin      // 20250309_143215
stats_YYYYMMDD_HHMMSS.csv        // 20250309_143215
metadata_YYYYMMDD_HHMMSS.txt     // 20250309_143215
```

**Naming scheme:**
- Year: 2025
- Month: 03 (March)
- Day: 09
- Hour: 14 (UTC)
- Minute: 32
- Second: 15

---

## CSV Output Format

### Column Headers
```
sequence_number, hw_timestamp_ns, sw_timestamp_ns, latency_us, 
src_ip, dst_ip, src_port, dst_port, stream_id, packet_size
```

### Sample Data
```csv
sequence_number,hw_timestamp_ns,sw_timestamp_ns,latency_us,src_ip,dst_ip,src_port,dst_port,stream_id,packet_size
0,1709900000000000000,1709900000000100000,0.1,3758096385,167772161,5000,12345,1,256
1,1709900000010000000,1709900000010050000,0.05,3758096385,167772161,5000,12345,1,264
2,1709900000020000000,1709900000020100000,0.1,3758096385,167772161,5000,12345,1,256
```

### Interpreting Values
- **src_ip=3758096385** → 225.0.0.1 (network byte order conversion needed)
- **latency_us=0.1** → Hardware received 100 nanoseconds before software timestamp
- **sequence_number=0,1,2,...** → Gap here means dropped packets

---

## Metadata File Contents

```
=== Packet Recording Session ===

Start Time: 2025-03-09 14:32:15
Recording Directory: /var/recordings
Stream ID: 1

Configuration:
  Max Packets: 100000
  Max Packet Size: 2048
  Buffer Size: 200 MB

Hardware:
  Adapter: EXAMcastReceiver / EFVIMcastReceiver
  MAC Address: 00:0F:53:00:00:01
  Interface: eth0

Multicast Subscription:
  Group: 225.0.0.1
  Port: 5000

Files Created:
  - packets_20250309_143215.bin (size TBD)
  - stats_20250309_143215.csv (size TBD)
  - metadata_20250309_143215.txt (this file)

=== End Session ===
```

---

## Performance Tuning

### CPU Optimization

```cpp
// If CPU usage high:
1. Move recorder to separate thread pool
2. Reduce stats() polling frequency
3. Consider increasing buffer size to reduce contention

// Linux: Set thread affinity
pthread_setaffinity_np(thread_id, CPU_AFFINITY_MASK);
```

### Disk Optimization

```bash
# Mount with optimal options
sudo mount -o noatime,nodiratime,discard /dev/nvme0n1 /var/recordings

# Check queue depth
cat /sys/block/nvme0n1/queue/nr_requests

# Monitor write throughput
iostat -x 1 | grep nvme

# Optimal: >400 MB/s sustained write speed
```

### Memory Optimization

```cpp
// Pre-allocate at startup to avoid runtime allocation
// (Already done in RecordingBuffer constructor)

// Use mlock if available for real-time constraints
// Not recommended unless necessary (pins 200 MB RAM)
```

---

## Monitoring During Recording

### Check Buffer Status
```cpp
void monitorBufferHealth(const std::shared_ptr<RecordingBuffer>& recorder) {
    auto stats = recorder->getStats();
    
    std::cout << "Total: " << stats.total_packets << " pkts" << std::endl;
    std::cout << "Drops: " << stats.dropped_packets << " pkts" << std::endl;
    std::cout << "Buffer fill: " << stats.fill_percentage << "%" << std::endl;
    
    if (stats.dropped_packets > 0) {
        std::cerr << "WARNING: Packet loss detected!" << std::endl;
    }
}
```

### Check Disk Space
```bash
# During recording session
watch -n 1 'df -h /var/recordings'

# Or programmatically
#include <sys/statvfs.h>
struct statvfs st;
statvfs("/var/recordings", &st);
uint64_t free_gb = (st.f_bavail * st.f_frsize) / (1024*1024*1024);
```

---

## Compliance & Audit

### Required Records

For financial compliance (MiFID II, Dodd-Frank):

✅ Packets recorded with timestamps ← packets_*.bin
✅ Sequence numbers for completeness ← stats_*.csv
✅ Drop detection and reporting ← stats_*.csv
✅ Configuration logged ← metadata_*.txt
✅ Immutable archive ← Write to WORM storage
✅ Retention policy ← 5+ years per regulations

### Verification

```bash
# Verify no drops
grep -c "^[0-9]" stats_*.csv | awk '{s+=$NF} END {print "Total packets: " s}'

# Check for gaps in sequence
awk -F, 'NR>1 {
  if (prev_seq+1 != $1 && prev_seq >= 0) 
    print "Gap at packet " $1 " (prev: " prev_seq ")"
  prev_seq = $1
}' stats_*.csv
```

---

## Security Considerations

### Access Control
```bash
chmod 600 /var/recordings/*.bin  # Only owner reads
sudo chown audit:audit /var/recordings/
```

### Encryption (Optional)
```bash
# Encrypt recorded files
openssl enc -aes-256-cbc -in packets_*.bin -out packets_*.bin.enc

# Store key separately
# Keep key in secure key management system (HSM/Vault)
```

### Integrity Check
```bash
# Generate checksums
sha256sum packets_*.bin > packets_*.bin.sha256

# Verify later
sha256sum -c packets_*.bin.sha256
```

---

See INTEGRATION_GUIDE.md for step-by-step code changes.
