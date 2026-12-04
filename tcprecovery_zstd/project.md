# TCP Recovery

This project is used to recover packets that were missed by the NSE UDP Recorder.

It reads missing sequence ranges from the available recovery input data, connects to the specified NSE endpoint, and reconstructs the missing packets into the recovery output location.

## Configuration

Example `config.json`:

```json
{
  "TCP_Recovery": [
    {
      "type": "FO",
      "ip": "172.28.124.30",
      "port": 10990,
      "start_stream": 1,
      "end_stream": 18
    }
  ],
  "base_path": "/DATA/Tbtdata",
  "recovery_path": "/DATA/Tbtdata",
  "compression": "none",
  "compression_level": 3,
  "request_gap_ms": 20,
  "recv_timeout_sec": 10,
  "range_mode": "all"
}
```

## Configuration details

- `TCP_Recovery`: list of recovery jobs for one or more derivatives
- `type`: market derivative type, such as `FO`
- `ip`: NSE server IP address
- `port`: NSE recovery port
- `start_stream` and `end_stream`: stream range to recover
- `base_path`: location of the missing log files and sequence range information
- `recovery_path`: directory where recovered data is written
- `compression`: `"none"` (default) writes `<recovery_path>/<date>/recovery/<type>_recovery_<stream>.bin`;
  `"zstd"` writes the same data zstd-compressed as `<type>_recovery_<stream>.bin.zst`
- `compression_level`: zstd level 1 (fastest) to 19 (smallest), default 3; used only with `"zstd"`
- `request_gap_ms`: wait between two recovery requests, default 20
- `recv_timeout_sec`: if the server sends nothing for this long during a request, the connection is dropped
  and the request is sent again from the first sequence not yet received, default 10. After 3 attempts in a
  row with no new data the range is logged as not recovered and the next one is requested.
  The timeout applies only once connected: `connect()` waits for the kernel's own SYN-retry timeout
  (about 2 minutes), so a recovery server that is slow to accept is not treated as a failure.
- `range_mode`: which ranges of the missinglog CSV to recover, default `"all"`
  - `"all"`: every range; starts a new recovery file
  - `"first_only"`: only the first range; starts a new recovery file
  - `"skip_first"`: every range except the first; **appends** to the existing recovery file

## Recovering the first range during market hours

The first range in each missinglog CSV is usually the gap from the start of the session (recorder started
late or joined mid-stream). It can be recovered during market hours instead of waiting for the close:

1. During market hours, run with `"range_mode": "first_only"`.
2. After market hours, run with `"range_mode": "skip_first"`. The remaining ranges are appended to the same
   `<type>_recovery_<stream>.bin` (or `.bin.zst`), so each stream still has one recovery file, in sequence
   order.

Notes:
- Run `skip_first` once, and only after a `first_only` run the same day. Running it twice appends the same
  data twice. A `first_only` or `all` run always starts the file fresh.
- Use the same `compression` setting for both runs, otherwise the two parts end up in a `.bin` and a
  `.bin.zst` file.
- With zstd, the appended part is new frames after the existing ones; `zstd -d` decodes the concatenated
  frames as one stream.

## Stopping

Ctrl-C, `kill` (SIGTERM) or a closed terminal (SIGHUP) stop the program cleanly: the record being received
is dropped, the output file is finished (zstd frame closed) and the log says up to which sequence each
stream was recovered. A second Ctrl-C kills the program at once. `kill -9` cannot be handled; then only the
request in progress is lost, everything before it still decodes.

## Compressed output

- Command line: `tcp_recovery <config.json> [--compress | --no-compress] [--compress-level N]`.
  The flags override the `compression` / `compression_level` config keys.
- `zstd -d <file>.bin.zst` (or `zstdcat`) gives back exactly the bytes the plain `.bin` would contain, so
  merge and other tools can read it after decompressing.
- Each completed recovery request (up to 300,000 sequences) is closed as its own zstd frame. If the program
  stops part-way, everything recovered before that point still decodes.
- With `range_mode` `"all"` or `"first_only"` the output file is overwritten, as before. If a file of the
  other format exists for the same stream from an earlier run, it is deleted, so the folder never holds two
  versions of the same stream. With `"skip_first"` the file is appended to and nothing is deleted.

## Build

```
mkdir build && cd build
cmake ..
make
```
Needs nlohmann_json, fmt and zstd (static `libzstd.a` for the default static build):
`sudo apt install nlohmann-json3-dev libfmt-dev libzstd-dev` on Ubuntu, or
`libzstd-devel libzstd-static` on RHEL. With `/opt/vcpkg` present, vcpkg supplies them from `vcpkg.json`.

## Purpose

This tool helps restore missing market data so downstream processing can continue without gaps.