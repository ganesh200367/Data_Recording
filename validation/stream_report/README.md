# Stream Report

Validates a day's stream-wise recorded NSE TBT data and writes one **interactive HTML page** per date and
segment, plus the same data as JSON. It reads every stream's files in parallel, whether they are plain `.bin`,
zstd `.bin.zst` or gzip `.bin.gz`.

This complements `recorder_validation/data_validator`, which checks only the merge files (first sequence,
last timestamp, missing count) and writes text logs. Stream Report also reads the recorded data, missing log,
recovery and merge files, plus an optional second source, and checks them against each other.

## What it reads

For each stream `<n>` of segment `<DT>` on date `<YYYYMMDD>`:

| File | Path | Needed |
|---|---|---|
| Recorded data | `<base_path>/<date>/data/<DT>_<n>_data.bin[.zst\|.gz]` | yes |
| Missing log | `<base_path>/<date>/missinglog/<DT>_<n>.csv` | optional |
| Recovery | `<recovery_path>/<date>/recovery/<DT>_recovery_<n>.bin[.zst\|.gz]` | optional |
| Merge | `<base_path>/<date>/merge/<DT>_merge_<n>.bin[.zst\|.gz]` | optional |
| Secondary source data | `<secondary_base_path>/<date>/data/<DT>_<n>_data.bin[.zst\|.gz]` | only if configured |

The format is detected from the file's first bytes, not from its name. One worker thread handles one file, and
a pool of `threads` workers handles all the files of the day. Each file is decoded in a single streaming pass
with 8 MB chunks, so memory use stays low even for multi-GB files.

## What the page shows

- **Overview**: a status (OK / WARN / FAIL) per stream, records, first and last sequence and time, gaps, whether
  the missing log matches, recovery coverage, merge completeness, the number of sequences still missing in the
  merge (**Merge missing**, sortable), latency and file size. Click a row for the
  stream's detail.
- **Gap heatmap**: missing sequence numbers per minute × stream. You can switch it to messages or latency. Below
  it is a table of **minutes where many streams lost packets at the same time**, which points to a shared cause
  such as the NIC, host, switch or exchange.
- **Message rate**: messages, orders or trades per minute for each stream, with toggles.
- **Latency**: local receive time minus exchange time. Percentiles per stream, a distribution and a per-minute
  maximum and mean.
- **Source 1 vs 2**: gaps missing on both sources (exchange side) vs on one source only (our side).
- **Stream detail**: all checks, sequence accounting from data to log to recovery to merge, an activity chart,
  file details (format, compression ratio, message types, errors) and a gap table with filters and paging.
- **Checks explained**: what each check means and its severity.

The page is a single self-contained file with no internet access needed, so you can copy it off the server and
open it in any browser. Light and dark themes are supported.

## Checks

| Area | Check | Level |
|---|---|---|
| data | file exists, decodes, has records, all records carry the stream's id | fail |
| data | first sequence is `expected_first_seq`; last record at or after `market_close`; first record's date = folder date | warn |
| data | no duplicates, out-of-order sequences or backward exchange timestamps; zstd/gzip not truncated; no partial record at the end | warn |
| missinglog | every missing sequence (start of day + gaps) is logged, and nothing logged is present in the data | warn |
| recovery | the recovery file contains every missing sequence | warn |
| merge | starts at `expected_first_seq`, no gaps, ends at or after `market_close` and at or after the data's last sequence | fail |
| secondary | sequences missing on both sources | info |

**Fit for consumption.** Separately from the status, each stream gets a READY / NOT READY verdict judged on the
merge file only: READY when the merge starts at `expected_first_seq`, its last record is later than
`consumption_after` and it has 0 missing sequence numbers. The page shows it as a card, a column (with a filter)
and a panel on the stream detail that lists which condition failed. The console prints it per stream.

A stream's status is its worst check. The process exits with **0** when no stream fails, **1** when at least one
fails and **2** on a usage or config error, so it can be used in scripts and cron.

Recovered records in a merge file are recognised by their local timestamp being equal to the exchange
timestamp, which is how `merge_zstd` writes them. They are counted separately and left out of latency.

## Merge-only report

With `"merge_only": true` or `--merge-only`, only `<base_path>/<date>/merge/<DT>_merge_<n>.bin[.zst|.gz]` is
read. The data file, missing log, recovery file and secondary source are skipped. Only the merge checks run, and
a missing merge file is a FAIL. The page then shows only merge metrics:

- Cards: streams, ready for consumption, merge files found, records, **merge missing** (sequence numbers not
  recovered), records filled from recovery, gap clusters.
- Streams table: records, first and last sequence and time, gaps, **merge missing**, filled from recovery, size.
- Gap heatmap, message rate and stream detail are built from the merge file, and the gap table lists the merge
  file's own gaps.
- The Latency and Source 1 vs 2 tabs are hidden.

The fit-for-consumption verdict is the same as in the full report.

## Config

```json
{
  "derivative": "FO",
  "num_stream": 18,
  "start_date": "20261202",
  "end_date": "20261202",
  "base_path": "/DATA/Tbtdata",
  "recovery_path": "/DATA/Tbtdata",
  "secondary_base_path": "",
  "output_path": "/DATA/live/stream_report",
  "check_recovery": true,
  "check_merge": true,
  "merge_only": false,
  "threads": 0,
  "market_close": "15:30",
  "consumption_after": "15:30",
  "expected_first_seq": 1,
  "cluster_min_streams": 0,
  "max_gap_rows": 5000
}
```

- `derivative`: `FO` or `CM`, used in file names.
- `num_stream`: validate streams `1..num_stream`. Alternatively, give `"streams": [1, 5, 9]` for specific streams.
- `start_date` / `end_date`: an inclusive date range. Days without a `<base_path>/<date>` folder are skipped.
- `base_path`: where `data/`, `missinglog/` and `merge/` live. `recovery_path`: where `recovery/` lives, which
  defaults to `base_path`.
- `secondary_base_path`: the Source 2 recording's base path for the comparison. Leave it empty to skip.
- `output_path`: where `stream_report_<date>_<DT>.html` and `.json` are written.
- `check_recovery` / `check_merge`: set to `false` to skip those files, for example during market hours.
- `merge_only`: set to `true` to read and report the merge files only (same as `--merge-only`). See
  [Merge-only report](#merge-only-report).
- `threads`: worker threads; `0` means all the CPUs the process may use.
- `market_close`: `HH:MM` exchange time the last record must reach.
- `consumption_after`: `HH:MM` exchange time the merge's last record must be later than for READY. Default `15:30`.
- `expected_first_seq`: normally `1`.
- `cluster_min_streams`: how many streams must have gaps in the same minute to list it as a cluster. `0` means
  half the streams, at least 2.
- `max_gap_rows`: the maximum number of gap rows per stream on the page. The counts are always complete.
- Optional: `max_gaps` (default 20000) and `max_runs` (default 200000) cap the in-memory gap and run lists per
  file. If a cap is hit, the page says so.

## Run

```bash
stream_report config.json                       # dates from the config
stream_report config.json --date 20261202       # one day
stream_report config.json --stream 5 --stream 9 # some streams only
stream_report config.json --threads 8
stream_report config.json --merge-only          # merge files only
```

The console prints one line per file as it is read, then a status per stream with every warning or failure,
and finally the report's path.

## Build

```bash
cmake -S . -B build
cmake --build build -j
```
The binary is linked statically by default, so `build/stream_report` can be copied to the servers on its own.
For a dynamic binary: `cmake -S . -B build -DSR_STATIC_BUILD=OFF`.

You need a C++17 compiler, nlohmann_json and zstd. zlib is optional: without its headers, `.gz` files are
decoded through the `gzip` command.

The page lives in `web/report.html`. It is embedded into the binary at build time, and CMake regenerates it
whenever the file changes. To work on it, edit the HTML and rebuild. To preview it, put a report JSON in place
of `__REPORT_JSON__`.

## Layout

```
include/Records.hpp    record layouts, timestamp helpers
include/Intervals.hpp  sequence-number range sets (normalize, intersect, subtract)
src/Reader.cpp         plain / zstd / gzip streaming readers, format detection
src/Analyzer.cpp       one pass over one file: sequences, counts, timestamps, latency, per-minute stats
src/Report.cpp         cross-file checks per stream, report JSON
src/main.cpp           config, parallel file pool, writes HTML + JSON, console summary
web/report.html        the interactive page
```
