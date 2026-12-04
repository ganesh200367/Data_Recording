#ifndef TCP_RECOVERY_HPP
#define TCP_RECOVERY_HPP

#include <string>
#include <set>
#include <mutex>
#include <cstdint>
#include <fstream>
#include <vector>

#include "OutputWriter.hpp"

struct SequenceRange {
    uint32_t _start;
    uint32_t _end;
};

// "range_mode": which ranges of the missinglog CSV to recover.
enum class RangeMode {
    All,        // "all": every range
    FirstOnly,  // "first_only": only the first range (the gap from session start, can run during market hours)
    SkipFirst   // "skip_first": every range except the first
};

auto ParseRangeMode(const std::string &value_) -> RangeMode;
auto ToString(RangeMode mode_) -> const char *;

// Settings from the config file.
struct RecoveryOptions {
    int request_gap_ms{20};      // "request_gap_ms": wait between two recovery requests
    int recv_timeout_sec{10};    // "recv_timeout_sec": a request with no data for this long is retried
    RangeMode range_mode{RangeMode::All};
};

// Ctrl-C / kill (SIGINT, SIGTERM, SIGHUP): finish the current output cleanly and stop.
// A second signal kills the process immediately.
void InstallStopHandlers();
auto StopRequested() -> bool;

class TCPRecovery {
public:
  // Modify the constructor to accept the binary file stream
  TCPRecovery(const std::string& ip_address_, uint16_t port_, uint16_t stream_id_, const std::string& bin_file_path_,const std::string& recovery_file_path_,std::string &csv_file_path_,
              const OutputOptions& output_options_, const RecoveryOptions& recovery_options_);

  
  void Run();
   
  auto ReadCSV(const std::string& file_path_) -> std::vector<SequenceRange>;
  auto CreateAndConnectSocket() -> int;
  void ValidateRange(uint32_t startSequenceNumber_, uint32_t endSequenceNumber_);
  // Pass the binary file stream by reference in the method
  auto  SendRecoveryRequest(uint32_t startSequenceNumber_, uint32_t endSequenceNumber_) -> long;
  // Rewritten recovery request result, see SendRecoveryRequest.
  enum class FetchResult { Done, Retry, Stopped };
  auto ReadLastSequenceNumber( const std::string& tbt_file_) -> uint32_t;
  auto GetSockfd() const -> int;

private:
  std::string _ip_address;
  uint16_t _port;
  std::set<uint32_t> _missing_sequence_numbers;
  std::mutex _mtx;
  uint16_t _streamId;
  int _sockfd;
   std::string _csv_path;
  std::string _binary_path;
  std::string _recovery_path;
  // Recovery output: plain .bin or zstd .bin.zst, see OutputWriter.
  OutputWriter _bin_file;
  RecoveryOptions _options;
  uint32_t _next_sequence{0};  // first sequence not yet written for the current request

  auto FetchOnce(uint32_t endSequenceNumber_, long &bytesWritten_) -> FetchResult;
  


};

#endif // TCP_RECOVERY_HPP
