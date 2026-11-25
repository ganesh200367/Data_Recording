#ifndef TCP_RECOVERY_HPP
#define TCP_RECOVERY_HPP

#include <string>
#include <set>
#include <mutex>
#include <cstdint>
#include <fstream>
#include <vector>

struct SequenceRange {
    uint32_t _start;
    uint32_t _end;
};

class TCPRecovery {
public:
  // Modify the constructor to accept the binary file stream
  TCPRecovery(const std::string& ip_address_, uint16_t port_, uint16_t stream_id_, const std::string& bin_file_path_,const std::string& recovery_file_path_,std::string &csv_file_path_);

  
  void Run();
   
  auto ReadCSV(const std::string& file_path_) -> std::vector<SequenceRange>;
  auto CreateAndConnectSocket() -> int;
  void ValidateRange(uint32_t startSequenceNumber_, uint32_t endSequenceNumber_);
  // Pass the binary file stream by reference in the method
  auto  SendRecoveryRequest(uint32_t startSequenceNumber_, uint32_t endSequenceNumber_) -> long;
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
  // Add ofstream member variable to store the binary file stream
  std::ofstream _bin_file;
  


};

#endif // TCP_RECOVERY_HPP
