# Quick Start Configuration

## 2 Things You Need to Configure

### #1: Recording Directory Path

Where should files be saved?

```cpp
std::string recording_dir = "/var/recordings";      // Recommended: absolute path
// or
std::string recording_dir = "./recordings";         // Alternative: relative path
// or
std::string recording_dir = "/mnt/fast_ssd/data";   // Custom: your storage

recorder->start(recording_dir);
```

**Requirements:**
- Must exist or be creatable
- Must have write permissions
- SSD recommended for >1M pkt/sec
- Typical: 100-300 GB for 1 hour of financial data

---

### #2: Stream ID

How to identify this recording stream?

```cpp
uint16_t stream_id = 1;         // Option A: Single stream
uint16_t stream_id = 225;       // Option B: Multicast group number
uint16_t stream_id = source_id; // Option C: From configuration file

recorder->recordPacketComponents(payload, size, src_ip, dst_ip, 
                                 src_port, dst_port, stream_id, sw_ts, hw_ts);
```

**Purpose:**
- Identifies packets in CSV files for filtering
- Useful for multiple concurrent recordings
- Used in compliance logs

---

## 3-Step Integration

1. **Add include** (1 line)
   ```cpp
   #include "EnhancedPacketRecorder.hpp"
   ```

2. **Start recorder** (1 line in constructor)
   ```cpp
   auto recorder = std::make_shared<EnhancedPacketRecorder>();
   recorder->start("/var/recordings");
   ```

3. **Record packets** (3 lines in handle_payload)
   ```cpp
   uint16_t stream_id = 1;
   recorder->recordPacketComponents(payload, size, src_ip, dst_ip,
                                   src_port, dst_port, stream_id, sw_ts, hw_ts);
   ```

---

## Automatic Outputs

Once running, 3 files created automatically:

| File | Purpose | Use Case |
|------|---------|----------|
| `packets_*.bin` | Binary replay | Forensic analysis, replay simulation |
| `stats_*.csv` | Drop detection + latency | Excel analysis, compliance reports |
| `metadata_*.txt` | Configuration log | Audit trail, business records |

Example filename: `packets_20250309_143215.bin`

---

## That's It!

Everything else is automatic:
- ✅ Packet sequencing
- ✅ Timestamp collection (HW + SW)
- ✅ File creation
- ✅ Drop detection
- ✅ CSV formatting
- ✅ Async writing

---

## Common Questions

**Q: Do I need to create the recording directory?**
A: Yes, `mkdir -p /var/recordings` first

**Q: What if the directory doesn't exist?**
A: `start()` returns false, check return value

**Q: Can I change stream_id per packet?**
A: Yes, it's a parameter to `recordPacketComponents()`

**Q: What's the performance cost?**
A: ~1-2 microseconds per packet, ~0.5 cores async writer

**Q: What if buffer fills?**
A: Packets dropped, detected in drop_count from `getStats()`

---

See INTEGRATION_GUIDE.md for detailed step-by-step with code examples.
