# TBT Merge — TbtDataProcessor

## Overview

`TbtDataProcessor.cpp` (see [nse/merge/TbtDataProcessor.cpp](nse/merge/TbtDataProcessor.cpp)) implements the merge-time processor used by the `merge` binary. The program reads a JSON configuration, launches per-stream worker threads for one or more derivative types (FO, CM, CD), and each thread runs `TbtDataProcessor::ProcessCoreData()` to handle TBT input under the configured base path.

This document derives its configuration details from `main.cpp` and explains the exact JSON fields the binary expects.



Run the binary with a single argument: the config file path.

```bash
./merge /path/to/config.json
```

If no argument is provided the program exits with a usage error.

## Configuration (exact keys used)

The top-level JSON must include at least:

- `TBT_Base_Path` (string): base filesystem path where per-stream TBT data is located.
- `derivative_type` (string): which derivative(s) to launch. Accepted values: `FO`, `CM`, `CD`, `CMCD`, `ALL`.

Depending on `derivative_type`, the config should contain one or more of the following objects:

- `fo_derivative` — configuration for FO streams
- `cm_derivative` — configuration for CM streams
- `cd_derivative` — configuration for CD streams

Each derivative object must include the integer fields used by `main.cpp`:

- `stream_start` — first stream id to launch (inclusive)
- `stream_end` — last stream id to launch (inclusive)
- `core_start` — CPU core index to assign to `stream_start` (subsequent streams increment core index)

Example minimal config:

```json
{
	"TBT_Base_Path": "/data/tbt",
	"derivative_type": "FO",
	"fo_derivative": {
		"stream_start": 0,
		"stream_end": 3,
		"core_start": 10,
        "core_end" :13
	}
}
```

Notes on behavior:

- For each stream in `stream_start..stream_end`, the program spawns a thread.
- The thread constructs `TbtDataProcessor(core, derivativeType, stream, basePath)` and calls `ProcessCoreData()`.
- `core_start` is used as a base CPU/core index; the code increments core index per stream.
- If `derivative_type` is `CMCD` the program will attempt to launch both `cm_derivative` and `cd_derivative` if present.
- If `derivative_type` is `ALL` the program will attempt to launch `fo_derivative`, `cm_derivative`, and `cd_derivative` if present.

If required keys are missing (for example `TBT_Base_Path`) the program prints an error and exits.

## Logging & Output

The program writes informational and error messages to stdout/stderr. The config currently does not include a built-in `log_level` handling in `main.cpp`; adjust logging in code or add a wrapper if you need configurable verbosity.



## Troubleshooting

- "Could not open config file": ensure the path is correct and the file is readable by the running user.
- "TBT_Base_Path is missing": add `TBT_Base_Path` to the top-level config.
- Threading issues: check `stream_start`/`stream_end` ranges and `core_start` assignments to avoid CPU/core conflicts on the host.

# Merge Recovery and UDP Receiver Data 
# Run After TCP Recovery 
=====Build Step==== 
1. mkdir build
2. cd build
3. cmake ..
4. make 

inside the build folder , you will have a merge binary which should be run with fo_merge for FO and cm_merge for CM 

timings 
FO - 4:00 PM  command ./merge fo_merge.json
CM -5:10 PM  command  ./merge cm_merge.json

