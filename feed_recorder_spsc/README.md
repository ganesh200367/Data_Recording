Feed Recorder — SPSC edition (standalone)

Purpose
- Same job as `feed_recorder/nse_feed_recorder`: record NSE multicast streams into per-stream files under
  `base_path/<YYYYMMDD>/`, with the same output format, the same NIC hardware timestamps and the same in-order
  sequencing. Only the gaps, meaning sequences that were not written, go to the missing log.
- The difference: each stream uses **two threads joined by a lock-free single-producer/single-consumer ring**.
  The thread that reads the socket never touches the disk, so a slow `write()` cannot back up the socket
  buffer and cause kernel drops.

Pipeline (per stream)
```
NIC ──► socket ──► [receiver thread, core_affinity]  ──► SPSC ring ──► [writer thread, writer_core_affinity] ──► files
                   recvmmsg (batch 64)                   64 B slots     in-order sequencing (FileWriter)
                   NIC/kernel timestamp                  lock-free      gap -> missinglog (immediately)
                   length check (38/45 only)                            late/duplicate -> ignored
                   push slot, publish once per batch                    buffered write + periodic flush
```

Files
- `nse_feed_recorder_spsc/main.cpp`: config, starts one receiver and one writer thread per stream, stats, shutdown.
- `include/SpscQueue.hpp`: bounded lock-free SPSC ring (cache-line separated indices, cached peer index,
  pre-faulted memory, batch publish).
- `include/NsePacket.hpp`: `StreamHeader` and the 64-byte `PacketSlot` queue entry.
- `src/UDPReceiver.cpp`: producer: socket setup, multicast join, timestamps, validation, push.
- `src/StreamWriter.cpp`: consumer: drains the ring in order and hands packets to `FileWriter`.
- `src/FileWriter.cpp`: sequencing, missing log, buffered writes, restart resume. Same logic as the original,
  plus optional zstd compression of the data file.
- `src/Timestamping.cpp`: NIC hardware timestamping (`SIOCSHWTSTAMP`, `SO_TIMESTAMPING`). Same as the original.
- `UDP_PACKET_LOSS.md`: where packets get lost before the socket when the missinglog has gaps but
  `kernel_drops` is 0, and how to check each stage.

Output files (identical format, read by `merge` and `tcprecovery`)
- `<date>/data/<DT>_<stream>_data.bin`: repeated records `[uint64 timestamp][raw packet]`, 38-byte (order) and
  45-byte (trade) messages only, strictly increasing sequence numbers.
  With compression on, the file is `<DT>_<stream>_data.bin.zst` instead (see Compression below).
- `<date>/missinglog/<DT>_<stream>.csv`: one `start,end` line (inclusive) per range that was **not written**:
  - gaps on the wire / kernel socket drops (seen as a sequence jump),
  - packets dropped because the SPSC ring was full (seen as a sequence jump; a range dropped just before shutdown
    is logged at shutdown, because the receiver records the highest sequence it saw),
  - a buffer lost to a disk write error (with compression: the whole current zstd frame, up to ~4 MB of records),
  - recorder started mid-session: `1,<first_seq-1>`.
  Packets that arrive after their range was already logged (reordered / duplicates) are ignored, as in the original.
- Restart-safe: on start it continues from the last sequence in the data file and truncates a half-written record.

Compression (optional, off by default)
- Enable with `--compress` on the command line or `"compression": "zstd"` in the config. The writer thread then
  writes `<DT>_<stream>_data.bin.zst`. Decompressing it gives back exactly the bytes the `.bin` file would contain.
- Level: `--compress-level N` or `"compression_level"`, 1 (fastest) to 19 (smallest), default 3. Command-line
  flags override the config; `--no-compress` forces a plain `.bin`.
- Timestamps are unaffected: they are taken on the receiver thread, and compression runs on the writer thread.
- Speed: level 3 compresses about 5.7 M packets/s on one core (level 1 about 6.6 M), so the ring does not back up at
  NSE rates. Levels above 9 are much slower and not recommended for live recording.
- Crash safety: the file is a series of independent zstd frames of ~4 MB of records each. Data is flushed to disk on
  the same `flush_interval_us` schedule as raw mode. If the recorder dies mid-frame, the next start truncates the
  unfinished frame, rewrites every whole record recovered from it as a new frame, and resumes from the right sequence.
- Do not switch compression on or off during a day. If today's file already exists in the other format, the
  recorder refuses to start, so the day is never split across `.bin` and `.bin.zst`.
- `merge`, the validators and `tcprecovery` read only `.bin`. Decompress first:
  `zstd -d <DT>_<stream>_data.bin.zst` (or stream it with `zstdcat`). A file from a recorder that crashed and was not
  restarted reports "truncated" at the end; everything before that point still decodes.
- Alternative: record raw and compress after market close with `zstd -19 -T0 --rm <file>`. This gives smaller
  files and adds no load during recording.

Timestamps
- Same as the original recorder: ns since 1980-01-01, IST wall-clock. `timestamp_source`: `hardware` (default,
  NIC PHC, needs root/CAP_NET_ADMIN and a PHC synced with `ptp4l`/`phc2sys`), `software` (kernel), `system`.
- The timestamp is taken on the receiver thread from the packet's control message, so time spent in the queue
  does not change it.

Config (`nse_feed_recorder_spsc/config.json`)
```
{
  "NSE_Feed_Recorder_Settings": [
    { "DerivativeType": "CM", "secondary_ip": "239.60.60.34", "interface": "10.238.50.131",
      "secondary_port": 10634, "stream_id": 4,
      "core_affinity": 41,          // receiver thread (isolated core recommended)
      "writer_core_affinity": 51 }  // optional, writer thread; -1/omitted = not pinned
  ],
  "base_path": "/DATA/test",
  "timestamp_source": "hardware",
  "hw_timestamp_offset_ns": 0,
  "socket_rcvbuf_bytes": 67108864,
  "busy_poll": true,                // receiver spins on its core
  "spsc_queue_capacity": 262144,    // slots per stream, power of two; x 64 B = 16 MB
  "writer_idle_sleep_us": 50,       // writer sleep when ring empty; 0 = spin (dedicate a core)
  "write_buffer_bytes": 1048576,
  "compression": "none",            // "none" = <stream>_data.bin, "zstd" = <stream>_data.bin.zst
  "compression_level": 3,           // zstd level 1..19, used only with "zstd"
  "flush_interval_us": 1000,
  "stats_interval_sec": 30
}
```
(`//` comments are documentation only.)

Stats (every `stats_interval_sec`)
- Same as the original: `seq`, `pkts`, `gaps`, `missing`, `kernel_drops`, `dup`, `bad`, `hw_ts`, `fallback_ts`, `write_err`.
- Added: `q` (current ring depth), `q_peak` (highest depth seen), and `q_drops` (packets lost because the ring was
  full). If `q_peak` gets close to `spsc_queue_capacity`, the disk is too slow: raise the capacity or use a faster disk.

Build and run
```
mkdir build && cd build
cmake ..            # Release by default; -DNSE_STATIC_BUILD=OFF for a dynamic binary
make
sudo ./nse_feed_recorder_spsc/nse_feed_recorder_spsc ../nse_feed_recorder_spsc/config.json
sudo ./nse_feed_recorder_spsc/nse_feed_recorder_spsc ../nse_feed_recorder_spsc/config.json --compress   # zstd output
```
Command line: `nse_feed_recorder_spsc <config.json> [--compress | --no-compress] [--compress-level N]` (`--help` lists them).

Dependencies (build machine only; the static binary needs nothing on the colo servers)
- nlohmann_json: from a CMake package (vcpkg/distro) if one is found, otherwise from `/usr/include/nlohmann`.
- zstd: from a CMake package (vcpkg) if one is found, otherwise the system library. The static build needs `libzstd.a`:
  - Ubuntu: `sudo apt install libzstd-dev`
  - RHEL: `sudo dnf install libzstd-devel libzstd-static` (may need the CRB or EPEL repository)
  - or point CMake at a copy: `cmake .. -DZSTD_INCLUDE_DIR=<dir> -DZSTD_LIBRARY=<path>/libzstd.a`
Stop with SIGINT / SIGTERM (`kill -TERM`, not `kill -9`). Receivers stop first, then each writer drains its ring,
logs any tail drops, flushes and exits.
