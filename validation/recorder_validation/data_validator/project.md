# Recorder Validation - Data Validator

This project validates recorded market data streams before further processing. It checks stream-wise data sanity and generates validation reports for each stream.

## Main source files

- `fo_validate/validate_fo.cpp`: primary validation logic for FO data
- `TBTStructure.cpp`: shared TBT record and data structure definitions

All other files in this project are required to build the validator on the server environment.

## Configuration

Example `config.json`:

```json
{
  "stream": 0,
  "start_date": "20260612",
  "end_date": "20260612",
  "base_path": "/DATA/Tbtdata/",
  "log_path": "/DATA/live/data_validator/fo_logs",
  "derivative": "FO",
  "num_stream": 18
}
```

Field descriptions:

- `stream`: stream number to validate; use `0` to validate all streams
- `start_date`: start date for validation in `YYYYMMDD` format
- `end_date`: end date for validation in `YYYYMMDD` format
- `base_path`: path to stream recorded merge data
- `log_path`: directory where validation reports are written
- `derivative`: market type, e.g. `FO` or `CM`
- `num_stream`: number of streams to validate (`18` for FO, `5` for CM)

## Notes

- This project is focused on validation and reporting.
- The server build requires all included files, even if only a few implement core validation logic.
- Use the generated log reports to diagnose stream-specific data issues.
