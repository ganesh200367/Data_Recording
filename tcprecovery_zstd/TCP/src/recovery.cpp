#include <arpa/inet.h> // For socket communication
#include <cerrno>
#include <csignal>
#include <sys/socket.h>
#include <sys/time.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <unistd.h> // For close()
#include <x86intrin.h>

#include "../include/Logger.hpp"
#include "../include/TCPRecovery.hpp"
#include "../include/TCPStructure.hpp"
#include <cstdint>
#include <algorithm>
#include <cstring> // For memset, memcpy
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>
#include <vector>

#define BUFFER_SIZE 4096
#define MAX_RETRIES 5

namespace {

volatile std::sig_atomic_t g_stop = 0;

void OnStopSignal(int /*signal_*/) { g_stop = 1; }

constexpr int kFirstRetryWaitMs = 1000;  // retry back-off: 1 s, 2 s, 4 s

// Sleeps in small steps so a stop signal is noticed quickly.
void SleepMs(int ms_) {
  for (int slept = 0; slept < ms_ && !StopRequested(); slept += 50) {
    std::this_thread::sleep_for(std::chrono::milliseconds(std::min(50, ms_ - slept)));
  }
}

// recv() exactly length_ bytes. false on timeout, error, signal or the server closing.
auto RecvExact(int sockfd_, char *data_, size_t length_) -> bool {
  size_t have = 0;
  while (have < length_) {
    long n = recv(sockfd_, data_ + have, length_ - have, 0);
    if (n > 0) {
      have += static_cast<size_t>(n);
      continue;
    }
    if (n < 0 && errno == EINTR && !StopRequested()) continue;
    return false;
  }
  return true;
}

} // namespace

void InstallStopHandlers() {
  struct sigaction action {};
  action.sa_handler = OnStopSignal;
  sigemptyset(&action.sa_mask);
  // No SA_RESTART: a blocked recv()/connect() returns EINTR so the stop is handled at once.
  // SA_RESETHAND: a second signal uses the default action, i.e. kills the process.
  action.sa_flags = SA_RESETHAND;
  sigaction(SIGINT, &action, nullptr);
  sigaction(SIGTERM, &action, nullptr);
  sigaction(SIGHUP, &action, nullptr);
}

auto StopRequested() -> bool { return g_stop != 0; }

auto ParseRangeMode(const std::string &value_) -> RangeMode {
  if (value_ == "all") return RangeMode::All;
  if (value_ == "first_only") return RangeMode::FirstOnly;
  if (value_ == "skip_first") return RangeMode::SkipFirst;
  throw std::invalid_argument("range_mode must be \"all\", \"first_only\" or \"skip_first\", got \"" + value_ + "\"");
}

auto ToString(RangeMode mode_) -> const char * {
  switch (mode_) {
  case RangeMode::FirstOnly: return "first_only";
  case RangeMode::SkipFirst: return "skip_first";
  case RangeMode::All: break;
  }
  return "all";
}

TCPRecovery::TCPRecovery(const std::string &ip_address_, uint16_t port_,
                         uint16_t stream_id_, const std::string &bin_file_path_, const std::string & recovery_path,
                         std::string &csv_file_path_, const OutputOptions &output_options_,
                         const RecoveryOptions &recovery_options_)
    : _ip_address(ip_address_), _port(port_), _streamId(stream_id_),
      _csv_path(csv_file_path_), _binary_path(bin_file_path_),
     _bin_file(recovery_path, output_options_), _options(recovery_options_)
      {
  // Check if the file is opened successfully
  if (!_bin_file.IsOpen()) {
    LOG(ERROR, "Failed to open binary file:  {}-->use sudo for file writing", _bin_file.Path());
  }
}

auto TCPRecovery::CreateAndConnectSocket() -> int {
  // int                sockfd;
  struct sockaddr_in serverAddr {};

  // Create a socket
  _sockfd = socket(AF_INET, SOCK_STREAM, 0);
  if (_sockfd < 0) {

    LOG(ERROR, "Socket Creation failed {}", _sockfd);

    return -1; // Return -1 on failure
  }
  // Set up the server address structure
  memset(&serverAddr, 0, sizeof(serverAddr));
  serverAddr.sin_family = AF_INET;
  serverAddr.sin_port = htons(_port);

  // Convert IP address and check for errors
  if (inet_addr(_ip_address.c_str()) == INADDR_NONE) {
    LOG(ERROR, "Invalid IP address : {}", _ip_address.c_str());
    close(_sockfd);
    return -1;
  }

  serverAddr.sin_addr.s_addr = inet_addr(_ip_address.c_str());

  // Connect to the server
  if (connect(_sockfd, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) <
      0) {
    perror("Connection issue");
    LOG(ERROR, "Failed to connect to {} : {}", _ip_address, _port);

    close(_sockfd);
    return -1;
  }

  // Timeouts are set only after connect(): SO_SNDTIMEO on a socket also caps a blocking connect(),
  // which then fails with EINPROGRESS while the exchange's load balancer is still slow to accept.
  // connect() keeps the kernel's own SYN-retry timeout, as in the earlier version.
  // A server that stops sending without closing the connection must not hang us forever:
  // recv() fails with EAGAIN after recv_timeout_sec, and the request is retried.
  struct timeval timeout {};
  timeout.tv_sec = _options.recv_timeout_sec;
  setsockopt(_sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
  setsockopt(_sockfd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

  // std::cout << "Connected to " << m_ip_address << ":" << m_port << std::endl;
  return _sockfd; // Return socket descriptor on success
}


auto TCPRecovery::ReadLastSequenceNumber(const std::string &filename_)
    -> uint32_t {
  // const size_t chunkSize = 64; // Adjust for performance based on message
  
  const uint16_t messageLength38 = 38;
  const uint16_t messageLength45 = 45;

  std::ifstream file(filename_, std::ios::binary);
  if (!file) {
    std::cout << "unable to open file";
    std::cout << "Filename: " << filename_ << std::endl;

    return 0;
  }

  // Move to the end of the file
  file.seekg(0, std::ios::end);
  std::streampos fileSize = file.tellg();
  if (fileSize < 38) // Minimum message size
  {
    std::cout << "File is too small to contain a valid message " << std::endl;
    return 0;
  }

  // Start reading the file in chunks from the end
  std::vector<char> buffer;
  uint16_t messageLength = 0;
  uint32_t sequenceNumber = 0;

  std::streampos pos = fileSize;

  buffer.resize(38);

  pos -= static_cast<std::streampos>(messageLength38);
  file.seekg(pos, std::ios::beg);

  file.read(buffer.data(), messageLength38);

  std::memcpy(&messageLength, buffer.data(), sizeof(messageLength));

  if (messageLength == messageLength38) {
    // Read sequence number at offset 4

    std::memcpy(&sequenceNumber, &buffer[4], sizeof(sequenceNumber));

    return sequenceNumber;
  }
  pos-=7;
    // std::fill(buffer.begin(), buffer.end(), 0);
    std::cout<<pos<<std::endl;  // back to -45 position
    
    buffer.resize(45);
    file.seekg(pos, std::ios::beg);
    file.read(buffer.data(), messageLength45);

     std::memcpy(&messageLength, buffer.data(), sizeof(messageLength));
     std::cout<<messageLength<<std::endl;
   
    if (messageLength == messageLength45)
    {
        // Read sequence number at offset 4

        std::memcpy(&sequenceNumber, &buffer[4], sizeof(sequenceNumber));

        return sequenceNumber;
    }

  std::cout << "no valid message found" << std::endl;
  return 0;
}
auto TCPRecovery::ReadCSV(const std::string &filePath_)
    -> std::vector<SequenceRange> {
  std::vector<SequenceRange> data;
  std::ifstream file(filePath_);

  if (!file.is_open()) {
    std::cerr << "Could not open the file!" << std::endl;
    return data;
  }

  std::string line;
  while (std::getline(file, line)) {
    std::stringstream ss(line);
    std::string col1Str;
    std::string col2Str;

    if (std::getline(ss, col1Str, ',') && std::getline(ss, col2Str, ',')) {
      SequenceRange row{};
      row._start = std::stoi(col1Str); // Convert string to int
      row._end = std::stoi(col2Str);
      data.push_back(row);
    }
  }

  file.close();
  return data;
}

// One connection: send the request for [_next_sequence, endSequenceNumber_] and write what comes back.
// Only complete records are written, so the output stays aligned even when a transfer breaks off;
// _next_sequence moves past every record written, which is where a retry resumes.
auto TCPRecovery::FetchOnce(uint32_t endSequenceNumber_, long &bytesWritten_) -> FetchResult {
  int sockfd = CreateAndConnectSocket();
  if (sockfd < 0) {
    return StopRequested() ? FetchResult::Stopped : FetchResult::Retry;
  }

  RecoveryRequest request{};
  request._messageType = 'R';
  request._streamID = _streamId;
  request._startSeqNumber = _next_sequence;
  request._endSeqNumber = endSequenceNumber_;

  if (send(sockfd, &request, sizeof(request), MSG_NOSIGNAL) != static_cast<long>(sizeof(request))) {
    perror("Failed to send recovery request");
    close(sockfd);
    return StopRequested() ? FetchResult::Stopped : FetchResult::Retry;
  }

  TCPResponse response{};
  if (!RecvExact(sockfd, reinterpret_cast<char *>(&response), sizeof(response))) {
    close(sockfd);
    if (StopRequested()) return FetchResult::Stopped;
    LOG(WARNING, "[WARNING] No response from server for {}-{}-{}", _streamId, _next_sequence, endSequenceNumber_);
    return FetchResult::Retry;
  }
  if (response._requestStatus != 'S') {
    close(sockfd);
    LOG(WARNING, "[WARNING] Server rejected request {}-{}-{}, status '{}'", _streamId, _next_sequence,
        endSequenceNumber_, response._requestStatus);
    return FetchResult::Retry;
  }

  std::vector<char> buffer(2 * BUFFER_SIZE);
  size_t have = 0;  // bytes in buffer, a partial record at most after each pass
  FetchResult result = FetchResult::Retry;
  bool wrote = false;

  while (true) {
    long nbytes = recv(sockfd, buffer.data() + have, buffer.size() - have, 0);
    if (nbytes == 0) {  // server closed the connection: transfer finished
      result = FetchResult::Done;
      break;
    }
    if (nbytes < 0) {
      if (errno == EINTR && !StopRequested()) continue;
      if (StopRequested()) {
        result = FetchResult::Stopped;
      } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
        // Nothing for recv_timeout_sec. Everything asked for already here: the server just did not close.
        if (_next_sequence > endSequenceNumber_) {
          result = FetchResult::Done;
        } else {
          LOG(WARNING, "[WARNING] Server stopped sending for {} s at sequence {} (request {}-{}-{})",
              _options.recv_timeout_sec, _next_sequence, _streamId, request._startSeqNumber, endSequenceNumber_);
        }
      } else {
        LOG(WARNING, "[WARNING] Connection error at sequence {}: {}", _next_sequence, strerror(errno));
      }
      break;
    }
    have += static_cast<size_t>(nbytes);

    // Write the complete records, keep the partial one at the end for the next recv().
    size_t pos = 0;
    bool corrupt = false;
    while (have - pos >= sizeof(StreamHeader)) {
      const auto *header = reinterpret_cast<const StreamHeader *>(buffer.data() + pos);
      const size_t length = header->_msglength;
      if (length < sizeof(StreamHeader) || length > BUFFER_SIZE) {
        corrupt = true;
        break;
      }
      if (have - pos < length) break;
      _next_sequence = header->_seqNo + 1;
      pos += length;
    }
    if (pos > 0) {
      if (!_bin_file.Write(buffer.data(), pos)) {
        LOG(ERROR, "Error writing to {}", _bin_file.Path());
      }
      bytesWritten_ += static_cast<long>(pos);
      wrote = true;
      std::memmove(buffer.data(), buffer.data() + pos, have - pos);
      have -= pos;
    }
    if (corrupt) {
      LOG(WARNING, "[WARNING] Bad record length from server at sequence {}, retrying from there", _next_sequence);
      break;
    }
  }
  close(sockfd);

  if (have > 0 && result != FetchResult::Done) {
    LOG(WARNING, "[WARNING] Dropped {} bytes of an incomplete record at sequence {}", have, _next_sequence);
  }
  // zstd: close the frame so everything recovered so far decodes even if the process dies later.
  if (wrote) _bin_file.EndFrame();
  return result;
}

// Recovers [startSequenceNumber_, endSequenceNumber_]. A transfer that breaks off is resumed from the first
// sequence not yet received. Gives up after MAX_RETRIES attempts in a row that bring no new data.
auto TCPRecovery::SendRecoveryRequest(uint32_t startSequenceNumber_,
                                      uint32_t endSequenceNumber_) -> long {
  long totalbytesreceived = 0;
  int failures = 0;
  int waitMs = kFirstRetryWaitMs;
  _next_sequence = startSequenceNumber_;

  while (!StopRequested()) {
    const uint32_t before = _next_sequence;
    const FetchResult result = FetchOnce(endSequenceNumber_, totalbytesreceived);
    if (result != FetchResult::Retry) break;

    if (_next_sequence != before) {  // made progress: start counting failures again
      failures = 0;
      waitMs = kFirstRetryWaitMs;
    }
    if (++failures >= MAX_RETRIES) {
      LOG(ERROR, "[ERROR] Max retries reached, not recovered: {}-{}-{}", _streamId, _next_sequence,
          endSequenceNumber_);
      break;
    }
    LOG(WARNING, "[WARNING] Retrying {}-{}-{} in {} ms ({}/{})", _streamId, _next_sequence, endSequenceNumber_,
        waitMs, failures, MAX_RETRIES);
    SleepMs(waitMs);
    waitMs *= 2;
  }
  return totalbytesreceived;
}

void ::TCPRecovery::ValidateRange(uint32_t startSequenceNumber_,
                                  uint32_t endSequenceNumber_)

{
  while (startSequenceNumber_ <= endSequenceNumber_ && !StopRequested()) {
    uint32_t currentEndSeqNumber =
        startSequenceNumber_ +
        299999; // Max 300,000 sequence numbers in one request
    if (currentEndSeqNumber > endSequenceNumber_) {
      currentEndSeqNumber = endSequenceNumber_; // Adjust to the remaining range
    }

    SendRecoveryRequest(startSequenceNumber_, currentEndSeqNumber);
    if (currentEndSeqNumber == endSequenceNumber_) break;
    SleepMs(_options.request_gap_ms);

    startSequenceNumber_ = currentEndSeqNumber + 1;
  }
}

void TCPRecovery::Run() {
  std::vector<SequenceRange> missingsequences = ReadCSV(_csv_path);
  if (_options.range_mode == RangeMode::FirstOnly && missingsequences.size() > 1) {
    missingsequences.resize(1);
  } else if (_options.range_mode == RangeMode::SkipFirst && !missingsequences.empty()) {
    missingsequences.erase(missingsequences.begin());
  }
  LOG(INFO, "Stream {}: range_mode {}, {} range(s) to recover", _streamId, ToString(_options.range_mode),
      missingsequences.size());

  uint32_t startSequenceNumber = 0;
  uint32_t endSequenceNumber = 0;

  for (size_t i = 0; i < missingsequences.size(); ++i) {
    startSequenceNumber = missingsequences[i]._start;
    endSequenceNumber = missingsequences[i]._end;
    if (i > 0) SleepMs(_options.request_gap_ms);
    if (StopRequested()) break;
    ValidateRange(startSequenceNumber, endSequenceNumber);
    if (StopRequested()) {
      LOG(WARNING, "[WARNING] Stopped by signal. Stream {}: recovered up to sequence {}; not recovered: {}-{} "
          "and {} more range(s) from {}", _streamId, _next_sequence - 1, _next_sequence, endSequenceNumber,
          missingsequences.size() - i - 1, _csv_path);
      break;
    }
  }

  if (!StopRequested()) {
    std::cout << "[INFO] Recovery from the CSV file done :" << std::endl;
  }
  // std::this_thread::sleep_for(std::chrono::milliseconds(1000));

  // // if there is any server crash between live hrs  or something else

  // uint32_t lastbinarysequence = ReadLastSequenceNumber(_binary_path);

  // std::cout << "Last Binary Sequence : " << lastbinarysequence << std::endl;

  // startSequenceNumber =  1;
  // endSequenceNumber = startSequenceNumber + 299999;
  // std::cout << startSequenceNumber << "-" << endSequenceNumber << std::endl;

  // long totalbytesreceived = 1;

  // while (totalbytesreceived > 0) {
  

  //   totalbytesreceived =
  //       SendRecoveryRequest(startSequenceNumber, endSequenceNumber);
  //   // std::cout << "Total Bytes Received :" << totalbytesreceived << std::endl;
  //   // sleep(1);
  //   startSequenceNumber = endSequenceNumber + 1;
  //   endSequenceNumber = startSequenceNumber + 299999;
  // }
  if (!_bin_file.Close()) {
    LOG(ERROR, "Failed to finish writing {}", _bin_file.Path());
  } else if (_bin_file.BytesIn() > 0) {
    LOG(INFO, "Wrote {} : {} bytes recovered, {} bytes on disk", _bin_file.Path(), _bin_file.BytesIn(),
        _bin_file.BytesOut());
  }
}
auto TCPRecovery::GetSockfd() const -> int { return _sockfd; }