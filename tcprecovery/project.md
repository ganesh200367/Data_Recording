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
  "recovery_path": "/DATA/Tbtdata"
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

## Purpose

This tool helps restore missing market data so downstream processing can continue without gaps.