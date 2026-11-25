Feed Recorder (standalone)

Purpose
- `feed_recorder` is a self-contained project whose sole responsibility is to record incoming market-data feeds and persist each feed to separate stream files for replay, analysis, and debugging. It does not depend on or require other projects in this repository to function.

Standalone details
- This project is designed to run independently on a host that has the required network access and any needed parser libraries. It expects only the files inside this directory (and optionally parser libraries supplied at deploy time). It does not import or link to code from sibling folders.

Recorder files (key locations)
- `nse_feed_recorder/main.cpp` — recorder entrypoint; parses args and starts capture workers.
- `nse_feed_recorder/config.json` — runtime configuration: `base_path`, feed endpoints, parser names, and recording options.
- `nse_feed_recorder/src/` — capture, decode, and writer implementations; creates separate output streams per configured feed.
- `nse_feed_recorder/include/` — public headers used by the recorder.
- `CMakeLists.txt` (project root and `nse_feed_recorder/CMakeLists.txt`) — build targets for the recorder binary.
- `vcpkg.json` — external dependencies for building the project.

Behavior summary
- Listens on configured multicast/UDP endpoints and binds to the specified local interface.
-Addition of local Timestamp as well 
- Writes feed data into separate files/streams under the configured `base_path` (one stream per feed/segment).
- Supports live capture .

Build and run 



mkdir build
cd build 
cmake ..
make

copy the binary we get from build 

./nse_feed_recorder config.json


```(config.json)
   {   "NSE_Feed_Recorder_Settings":  
    [
      {
        "DerivativeType": "CM",
        "secondary_ip": "239.60.60.34",
        "interface": "10.238.50.131  ",
        "secondary_port": 10634,
        "stream_id": 4,
        "core_affinity": 41
      }
    ],
    "base_path":"/DATA/test"
}

```