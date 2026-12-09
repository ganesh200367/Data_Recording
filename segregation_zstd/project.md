# Token-wise Segregation (zstd input)

Same as `segregation`, but reads the zstd merge files written by `merge_zstd`.

- Input: `<tbt_file_path>/<date>/merge/<derivative_type>_merge_<stream>.bin.zst`
  (a plain `.bin` is also accepted, for merge runs with `"compression": "none"`; if both exist the run stops).
- Output (unchanged): one `<token>.gz` per token under `base_output_directory/<year>/<month>/<day>/`,
  and the counter log `shared_base_directory/<date>/<date>_<stream>.csv`
  (`token,order_ticks,trade_ticks,total_traded_qty`).

## Build

Needs zlib (`zlib1g-dev`), zstd (`libzstd-dev`) and nlohmann-json (`nlohmann-json3-dev`).

```bash
cmake -B build -S .
cmake --build build
# binary: build/token_zstd
```

## Configuration

`config.json` has the same keys as in `segregation`:

```json
{
  "tbt_file_path": "/MinixNAS/live/nse/tbt/",
  "base_output_directory": "/MinixNAS/raw/nse/cm_token/",
  "shared_base_directory": "/home/kganesh/cm/cm_logs/",
  "derivative_type": "CM"
}
```

## Run

```bash
token_zstd <YYYYMMDD> <STREAM> <CONFIG_FILE>
```

In `token.sh`, set `NUM_STREAMS` and `START_DATE` as needed (FO: `NUM_STREAMS=18`, CM: `NUM_STREAMS=5`),
and the binary/config paths.
