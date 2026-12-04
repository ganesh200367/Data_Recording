Feed Recorder (standalone)

Purpose
- `feed_recorder` is a self-contained project whose sole responsibility is to record incoming market-data feeds and persist each feed to separate stream files for replay, analysis, and debugging. It does not depend on or require other projects in this repository to function.

Standalone details
- This project is designed to run independently on a host that has the required network access and any needed parser libraries. It expects only the files inside this directory (and optionally parser libraries supplied at deploy time). It does not import or link to code from sibling folders.

Recorder files (key locations)
- `nse_feed_recorder/main.cpp` — recorder entrypoint; parses args and starts capture workers.
- `nse_feed_recorder/config.json` — runtime configuration: `base_path`, feed endpoints, parser names, and recording options.
- `nse_feed_recorder/src/` — capture, decode, and writer implementations; creates separate output streams per configured feed.
- `nse_feed_recorder/include/` — public headers used by the recorder.
- `CMakeLists.txt` (project root and `nse_feed_recorder/CMakeLists.txt`) — build targets for the recorder binary.
- `vcpkg.json` — external dependencies for building the project.

Behavior summary
- One pinned thread per stream joins the multicast group on the configured interface and reads packets in batches (`recvmmsg`).
- Every packet gets a local receive timestamp (see "Timestamps" below).
- Writes feed data into separate files/streams under `base_path/<YYYYMMDD>/` (one stream per feed/segment).
- Any sequence gap is appended immediately to the stream's missing log, which the TCP recovery process reads.
- Restart-safe: on start it continues from the last sequence already in the data file (and cuts off a half-written
  record left by a crash), so a restart does not re-report already recorded data as missing.
- SIGINT / SIGTERM flush all buffers to disk before exit. Use `kill -TERM`, not `kill -9`.

Output files (format unchanged, read by `merge` and `tcprecovery`)
- `<date>/data/<DT>_<stream>_data.bin` — repeated records `[uint64 timestamp][raw packet]`. Raw packet starts with
  the 8-byte stream header (`uint16 msg_len, uint16 stream_id, uint32 seq`); only 38-byte (order) and 45-byte (trade)
  messages are stored.
- `<date>/missinglog/<DT>_<stream>.csv` — one `start,end` line (inclusive) per gap. A recorder started mid-session
  logs `1,<first_seq-1>` so recovery fetches the beginning of the day.

Timestamps
- Stored as nanoseconds since 1980-01-01, IST wall-clock (same format as before).
- `timestamp_source: "hardware"` (default) — the NIC stamps each packet as it arrives. The recorder enables this on the
  interface at start-up (`SIOCSHWTSTAMP`, rx filter "all"); this needs root / CAP_NET_ADMIN. Check NIC support with
  `ethtool -T <iface>` (needs `hardware-receive` and receive filter `all`).
  The NIC clock (PHC) must be synced to system time, otherwise stamps are in the NIC's own timebase:
  run `ptp4l` + `phc2sys`, or `phc2sys -s CLOCK_REALTIME -c <iface> -O 0` to slave the PHC to system time.
  If the PHC runs on TAI, set `hw_timestamp_offset_ns` to `-37000000000`. A warning is printed if the first NIC
  stamp is more than 1 s away from system time.
  Packets the NIC did not stamp fall back to the kernel timestamp (counted as `fallback_ts` in stats).
- `"software"` — kernel timestamp when the driver hands the packet to the network stack.
- `"system"` — system clock when the recorder reads the packet (old behaviour).

Stats (printed every `stats_interval_sec`)
- `gaps` / `missing`: gap lines written and sequence numbers they cover.
- `kernel_drops`: packets dropped by *our* socket buffer (server too slow / buffer too small). If gaps appear while
  this stays 0, the loss happened before our server.
- `dup`: late or repeated sequences that were ignored. `bad`: packets with an unexpected length.
- `hw_ts` / `fallback_ts`: how many written packets got a NIC vs. software timestamp.

Build and run 



mkdir build
cd build 
cmake ..
make

copy the binary we get from build 

./nse_feed_recorder config.json


```(config.json)
   {   "NSE_Feed_Recorder_Settings":  
    [
      {
        "DerivativeType": "CM",
        "secondary_ip": "239.60.60.34",
        "interface": "10.238.50.131  ",
        "secondary_port": 10634,
        "stream_id": 4,
        "core_affinity": 41
      }
    ],
    "base_path":"/DATA/test",

    "timestamp_source": "hardware",   // optional: hardware | software | system
    "hw_timestamp_offset_ns": 0,      // optional: added to NIC stamps (e.g. -37000000000 for a TAI PHC)
    "socket_rcvbuf_bytes": 67108864,  // optional: per-socket kernel buffer (64 MB)
    "busy_poll": true,                // optional: spin on the core (lowest drop risk); false = sleep in poll()
    "write_buffer_bytes": 1048576,    // optional: per-stream write buffer
    "flush_interval_us": 1000,        // optional: max time data sits in the buffer once the socket is idle
    "stats_interval_sec": 30          // optional
}

```
(The `//` comments are for documentation only; JSON does not allow them in the real file.)

Run as root (needed for NIC timestamping and the large socket buffer). Without root it still records, using kernel
timestamps, and warns about it at start-up.