# Token-wise Segregation

This project is used to separate token-wise data from stream-wise market data.

The segregation process runs in parallel across all streams and writes the resulting counter logs for ticks into a separate output file. A wrapper is used to manage all stream instances efficiently.

## Configuration

Example `config.json`:

```json
{
  "tbt_file_path": "/MinixNAS/live/nse/tbt/",
  "base_output_directory": "/MinixNAS/raw/nse/cm_token/",
  "shared_base_directory": "/home/kganesh/cm/cm_logs/",
  "derivative_type": "CM"
}
```

### Configuration details

- `tbt_file_path`: path to the live stream TBT data
- `base_output_directory`: destination directory where segregated token data is written
- `shared_base_directory`: directory where logs for all counters such as `N`, `M`, `X`, and `T` are stored
- `derivative_type`: market derivative type, such as `CM` or `FO`

## Runtime note

In `token.sh`, the values `NUM_STREAM` and `TODAY_DATE` must be updated based on the requirement:

- For FO: `NUM_STREAM=18`
- For CM: `NUM_STREAM=5`

## Purpose

This workflow helps organize raw stream data into token-based output so it can be used for downstream processing and validation.