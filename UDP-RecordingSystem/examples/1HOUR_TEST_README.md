# 1-Hour Sequence Gap Detection Test

## Overview

This test captures UDP market data for 1 hour and checks for missing sequence numbers to detect packet loss. The system logs:

1. **Hardware timestamps** - Precise NIC timestamps from libpcap
2. **Software timestamps** - System clock timestamps  
3. **Order messages** - Parsed 46-byte order packets with full structure dumps
4. **Other data sources** - All UDP traffic excluding target multicast

## Configuration

The test uses `data_sources_config.json`:

```json
{
  "recording": {
    "duration_seconds": 3600,  // 1 hour
    "log_file_path": "/home/kganesh/exanic/logs/udp_packet_sources.log",
    "recording_dir": "/home/kganesh/exanic/recordings"
  },
  "capture": {
    "interface": "enp1s0",
    "interface_ip": "10.176.32.131",
    "bpf_filter": "udp"
  },
  "target_multicast": {
    "ip": "239.70.70.31",
    "port": 10831,
    "exclude": true
  }
}
```

## Tools Used

### 1. live_source_logger (1 hour, logs all UDP except excluded)

```bash
sudo ./live_source_logger data_sources_config.json
```

**Outputs:**
- `udp_packet_sources.log` - Text format with hw+sw timestamps
- `udp_packet_sources.csv` - Spreadsheet format

**Columns:**
```
pkt_id, src_ip, src_port, dst_ip, dst_port, protocol, payload_size, hw_timestamp_ns, sw_timestamp_ns
```

### 2. live_order_extractor (1 hour, extracts order messages)

```bash
sudo ./live_order_extractor enp1s0 /path/to/orders.log /path/to/orders.csv 3600
```

**Outputs:**
- `orders.log` - Detailed packet structures with hex dumps
- `orders.csv` - Order data with sequence numbers and timestamps

**CSV Columns:**
```
order_id, msg_type, timestamp, order_id_field, token, order_type, price, quantity, hw_timestamp_ns
```

**Log Contains (first 5 + every 100th packet):**
- StreamHeader: localtimestamp, msglength, streamId, seqNo
- OrderMessage: messageType, timestamp, orderID, token, orderType, price, quantity
- Hardware timestamp (from NIC)
- Complete packet hex dump

### 3. order_processor (post-analysis, detects gaps)

```bash
./order_processor /path/to/orders.bin
```

**Analysis Output:**
- Total packets per stream
- Sequence gaps detected with ranges (e.g., "Seq 100 -> 105 (6 missing)")
- Summary: complete sequence or missing packets

## Running the Test

### Option A: Automated Script

```bash
cd /home/kganesh/exanic
bash RUN_1HOUR_TEST.sh
```

The script:
1. Starts both capture tools with 1-hour timeout
2. Monitors process PIDs
3. Waits for completion
4. Summarizes results

### Option B: Manual Execution

**Terminal 1** - Start source logger:
```bash
cd /home/kganesh/exanic
sudo ./live_source_logger data_sources_config.json
```

**Terminal 2** - Start order extractor:
```bash
cd /home/kganesh/exanic
sudo ./live_order_extractor enp1s0 logs/orders.log logs/orders.csv 3600
```

Both will run for 3600 seconds and exit automatically.

### Option C: Custom Configuration

**Change duration** (edit in place):
```bash
# Edit config file
vim data_sources_config.json
# Change "duration_seconds": 3600 to desired value
```

**Change interface** (pass as argument):
```bash
# For live_order_extractor only
sudo ./live_order_extractor enp1s0np0 logs/orders.log logs/orders.csv 3600
```

## Monitoring During Test

### Check live status (in another terminal):

```bash
# Monitor packet count in real-time
tail -f /home/kganesh/exanic/logs/orders.log | grep -E "Packet|hardware"

# Check CSV file size growing
watch -n 5 'wc -l /home/kganesh/exanic/logs/orders.csv; ls -lh /home/kganesh/exanic/logs/*.csv'

# Count packets received
awk 'END {print NR-1}' /home/kganesh/exanic/logs/orders.csv
```

## Analyzing Results

### After test completes:

```bash
cd /home/kganesh/exanic

# Quick summary
echo "=== ORDERS CAPTURED ==="
wc -l logs/orders.csv
echo ""
echo "=== UDP SOURCES FOUND ==="
echo "non-target multicast sources:"
awk -F',' '!/239\.70\.70\.31/ && NR>1 {print $2":"$3}' logs/udp_packet_sources.csv | sort -u

echo ""
echo "=== SEQUENCE ANALYSIS ==="
# If you have the binary file:
./order_processor logs/orders.bin

# Or from CSV directly:
awk -F',' 'NR>1 {
    stream=$2
    seq=$3
    if (prev_stream[stream] && seq != prev_stream[stream]+1) {
        print "Stream " stream ": Gap at seq " prev_stream[stream]+1 "-" seq-1
    }
    prev_stream[stream] = seq
}' logs/orders.csv
```

## Expected Outputs

### Sample orders.log output:

```
========== STREAM HEADER ==========
Message Length:     46 bytes
Stream ID:          1
Sequence Number:    1234

========== ORDER MESSAGE ==========
Message Type:       'N' (NEW)
Timestamp (ns):     1234567890000000000
Order ID:           5000.000000
Token:              1001
Order Type:         'B' (BUY)
Price (Paise):      1500
Quantity:           100

========== HARDWARE TIMESTAMP ==========
HW Timestamp (ns):  1234567890123456

========== PACKET BYTES (HEX) ==========
0x0000: 00 00 00 00 00 00 04 d2 00 2e 00 01 00 00 04 d2 
0x0010: 4e 11 22 33 44 55 66 77 88 99 aa bb cc dd ee ff 
...
```

### Sequence gap analysis output:

```
=== SEQUENCE GAP ANALYSIS ===

[Stream 1] 3600 packets
  GAP: Seq 1500 -> 1505 (6 missing)
  GAP: Seq 2000 -> 2002 (3 missing)
  ✗ Total gaps: 9 sequences

[SEQUENCE SUMMARY]
  Streams: 1
  Missing sequences: 9
  ✗ WARNING - 9 packets appear to be missing
```

## Troubleshooting

### No packets captured

```bash
# Check interface is correct
ip addr show enp1s0

# Check if UDP traffic exists
sudo tcpdump -i enp1s0 udp -c 10

# Verify BPF filter compiles
sudo tcpdump -i enp1s0 'udp' -D
```

### Permission errors

```bash
# Ensure running with sudo
sudo ./live_order_extractor ...

# Or add capabilities (one-time)
sudo setcap cap_net_raw=ep ./live_order_extractor
```

### Tools not in PATH

```bash
# Navigate to tool directory first
cd /home/kganesh/exanic

# Or specify full path
/home/kganesh/exanic/./live_order_extractor ...
```

## Files Generated

| File | Purpose | Size (1hr typical) |
|------|---------|-------------------|
| `orders.log` | Packet structures (human) | 5-50 MB |
| `orders.csv` | Order data (machine) | 1-10 MB |
| `orders.bin` | Binary packets | 2-20 MB |
| `udp_packet_sources.log` | All sources (human) | 10-100 MB |
| `udp_packet_sources.csv` | Sources (machine) | 2-20 MB |

## Interpreting Sequence Gap Results

### Complete sequence (no loss):
```
✓ COMPLETE - No packet loss detected!
```

### Gaps detected:
```
GAP: Seq 100 -> 105 (6 missing)
```
Means packets with sequence 100, 101, 102, 103, 104, 105 are missing.

### Multiple streams:
If capturing from multiple multicast groups, each is analyzed separately.

## Next Steps

After 1-hour test:

1. **Check packet loss** - Use sequence gap analysis
2. **Validate timestamps** - Verify hardware vs software sync
3. **Analyze distribution** - Check token/contract distribution
4. **Export for trading** - CSV ready for downstream systems
5. **Archive recordings** - Keep binary for compliance

---

**Test Duration:** 1 hour
**Expected Completion:** Automatic after 3600 seconds
**Troubleshooting:** See log files in `/home/kganesh/exanic/logs/`
