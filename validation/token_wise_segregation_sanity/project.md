# Token-wise Segregation Sanity Check

This project validates that token-wise traded quantity data matches the bhavcopy reference files.
It is intended only for checking the token-wise segregation process and logging any discrepancies.

If any issues are found during validation, they are written to the log file created by the script.

## Versions

There are two versions available:

1. Local binary version with `config.json`
2. Colo script version for use on the data center

Both versions use existing files and do not require reading all token gz files.

## 1. Local version

Run:

```bash
./trade_qty_sanity
```

Example `config.json`:

```json
{
  "TOKENDATA_PATH": "/DATA/TokenData/",
  "BHAVCOPY_PATH": "/devops/reference_files",
  "DATE": "2026-05-05",
  "NUM_CORES_TO_USE": 60
}
```

Field descriptions:
- `TOKENDATA_PATH`: path to token data files
- `BHAVCOPY_PATH`: base path for bhavcopy reference files
- `DATE`: date to validate
- `NUM_CORES_TO_USE`: number of parallel files to process

## 2. Colo script version

Run:

```bash
./bhav_check.sh yyyymmdd
```

Sample configuration:

```bash
BHAVCOPY_BASE="/devops/reference_files"
SECONDARY_BASE="/DATA/live/token_wise_segregation/fo/live_logs"

# Bhavcopy file path
BHAVCOPY_FILE="$BHAVCOPY_BASE/$DATE/BhavCopy_NSE_FO_0_0_0_${DATE}_F_0000.csv"

# Secondary directory path
SECONDARY_DIR="$SECONDARY_BASE/$DATE"

# Log directory and file
LOG_DIR="./$DATE"
LOG_FILE="$LOG_DIR/TradeQtySanity.txt"
```

If any issues occur, details are logged to `TradeQtySanity.txt` under the date directory.

```