# Data Simulation Sanity Check

This project validates the simulation process by checking each running instance for expected start and end values.

The main script is `sim_sanity.py` under `data_simulation_sanity/fo`.
It inspects each instance directory and verifies:

- `combined.csv` contents
- `process.log` entries
- correct simulation start and end timing

## Run

```bash
python3 sim_sanity.py yyyymmdd
```

## Configuration

The following variables are defined in `sim_sanity.py`:

```python
BASE_PATH = "/DATA/live/data_simulation/fo/instances"
ISSUE_BASE_PATH = "/DATA/live/data_simulation_sanity/fo"
START_TIME = "09:07:01"
END_TIME = "15:30:00"
EPOCH_1980_OFFSET = 315532800
MAX_JOBS = 50
```

### Description

- `BASE_PATH`: root folder for simulation instance directories
- `ISSUE_BASE_PATH`: base directory where issue files are stored when a problem is detected
- `START_TIME`: expected start time for FO simulation (`09:07:01` or `09:15:01`for FO, `09:00:01` for CM)
- `END_TIME`: expected end time (`15:30:00` for FO, `17:00:00` for CM)
- `EPOCH_1980_OFFSET`: epoch offset used for timestamp conversion from 1980
- `MAX_JOBS`: maximum number of parallel files processed during validation

## Purpose

Use this project to ensure the simulation pipeline is running correctly and to capture any instance-level issues early.
Problems are logged in the issue directory so they can be reviewed and fixed.
