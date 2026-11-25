#include <arpa/inet.h> // For socket communication
#include <fcntl.h>
#include <sys/epoll.h>
#include <unistd.h> // For close()
#include <x86intrin.h>

#include "../include/Logger.hpp"
#include "../include/TCPRecovery.hpp"
#include "../include/TCPStructure.hpp"
#include <cstdint>
#include <cstring> // For memset, memcpy
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>
#include <vector>

#define BUFFER_SIZE 4096
#define MAX_RETRIES 3

TCPRecovery::TCPRecovery(const std::string &ip_address_, uint16_t port_,
                         uint16_t stream_id_, const std::string &bin_file_path_, const std::string & recovery_path,
                         std::string &csv_file_path_)
    : _ip_address(ip_address_), _port(port_), _streamId(stream_id_),
      _csv_path(csv_file_path_), _binary_path(bin_file_path_),
     _bin_file(recovery_path, std::ios::binary | std::ios::trunc)
      {
  // Check if the file is opened successfully
  if (!_bin_file.is_open()) {
    LOG(ERROR, "Failed to open binary file:  {}-->use sudo for file writing", bin_file_path_);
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
  // fcntl(sockfd, F_SETFL, O_NONBLOCK);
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

auto TCPRecovery::SendRecoveryRequest(uint32_t startSequenceNumber_,
                                      uint32_t endSequenceNumber_) -> long {
  char buf[BUFFER_SIZE];
  long totalbytesreceived = 0;
  int retrycount = 0; // Initialize retry counter
  int waittime = 5;

  while (retrycount < MAX_RETRIES) {
    // Create the Recovery Request
    RecoveryRequest request{};

    request._messageType = 'R';
    request._streamID = _streamId;
    request._startSeqNumber = startSequenceNumber_;
    request._endSeqNumber = endSequenceNumber_;

    // Create socket and connect to server
    int sockfd = CreateAndConnectSocket();

    // Write the request to socket

    long byteswritten = write(sockfd, &request, sizeof(request));

    if (byteswritten < 0) {
      perror("Failed to send data");

      std::cout << request._streamID << "-" << request._startSeqNumber << "-"
                << request._endSeqNumber << std::endl;
      retrycount++;
      close(sockfd);
    }

    long rbytes = recv(sockfd, buf, 10, 0);
    // total_bytes_received += nbytes;
    std::this_thread::sleep_for(std::chrono::milliseconds(waittime));
    waittime *= 2;
    auto *responsebuffer = reinterpret_cast<TCPResponse *>(buf);

    if (rbytes > 0) {
      // std::cout << "Bytes received: " << nbytes << std::endl;

      if (responsebuffer->_requestStatus == 'S') {
        while (true) {
          char buffer[BUFFER_SIZE];
          // if (events[0].events & EPOLLIN) {
          long nbytes = recv(sockfd, buffer, BUFFER_SIZE, 0);

          totalbytesreceived += nbytes;
          //---------------------------------------------//
          _bin_file.write(buffer, nbytes);
          if (!_bin_file) {
            std::cerr << "File is not in a good state ,Error writing to file !"
                      << std::endl;
            // return;
          }

          //---------------------------------------------//
          if (nbytes <= 0) {
            break;
          }
        }
        close(sockfd);
        break; // Exit loop, response received
      }
      if (responsebuffer->_requestStatus == 'E') { // retry

        std::cout << "[WARNING] Error response received. Retrying... (" << retrycount + 1
                  << "/" << MAX_RETRIES << ")" << std::endl;

        retrycount++;
        close(sockfd);
      } else {
        std::cout << "status :" << responsebuffer->_requestStatus << std::endl;
        retrycount++;
        close(sockfd);
      }
    } else {
      retrycount++;
      close(sockfd);
    }
  }

  if (retrycount == MAX_RETRIES) {
    std::cout << "[INFO] Max retries reached. No response from server." << std::endl;
    std::cout << _streamId << "-" << startSequenceNumber_ << "-"
              << endSequenceNumber_ << std::endl;
  }
  return totalbytesreceived;
}

void ::TCPRecovery::ValidateRange(uint32_t startSequenceNumber_,
                                  uint32_t endSequenceNumber_)

{
  while (startSequenceNumber_ <= endSequenceNumber_) {
    uint32_t currentEndSeqNumber =
        startSequenceNumber_ +
        299999; // Max 300,000 sequence numbers in one request
    if (currentEndSeqNumber > endSequenceNumber_) {
      currentEndSeqNumber = endSequenceNumber_; // Adjust to the remaining range

      SendRecoveryRequest(startSequenceNumber_, currentEndSeqNumber);
      std::this_thread::sleep_for(std::chrono::milliseconds(20));

      break;
    }
    

    SendRecoveryRequest(startSequenceNumber_, currentEndSeqNumber);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    startSequenceNumber_ = currentEndSeqNumber + 1;
  }
}

void TCPRecovery::Run() {
  std::vector<SequenceRange> missingsequences = ReadCSV(_csv_path);

  uint32_t startSequenceNumber = 0;
  uint32_t endSequenceNumber = 0;

  for (const auto &row : missingsequences) {
    startSequenceNumber = row._start;
    endSequenceNumber = row._end;
    ValidateRange(startSequenceNumber, endSequenceNumber);
  }

  std::cout << "[INFO] Recovery from the CSV file done :" << std::endl;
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
  _bin_file.close();
}
auto TCPRecovery::GetSockfd() const -> int { return _sockfd; }