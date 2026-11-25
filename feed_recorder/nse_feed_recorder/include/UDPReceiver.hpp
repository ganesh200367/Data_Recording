#ifndef UDPRECEIVER_H
#define UDPRECEIVER_H

#include <ifaddrs.h>

#include <string>

#include "FileWriter.hpp"

class UDPReceiver {
  public:
    UDPReceiver(std::string derivative_, std::string multicast_group_, std::string network_interface_, uint16_t port_,
                uint16_t stream_id_, FileWriter &file_writer_);
    void SetupSocket();
    void HandleReceive(bool is_primary_);
    [[nodiscard]] auto GetSockfd() const -> int;

    // auto GetInterfaceAddress(const std::string &interface_name_) ->
    // std::string;

  private:
    std::string _m_multicast_group;
    std::string _m_network_interface;
    uint16_t    _m_port;
    uint16_t    _m_stream_id;
    std::string _m_derivative;
    FileWriter &_m_file_writer;
    int         _m_sockfd;
};

#pragma pack(1)

 struct StreamHeader{
    uint16_t _msglength;
    uint16_t _streamId;
    uint32_t _sequenceNumber;
} ;
// static_assert(sizeof(StreamHeader)==8);
#pragma pack()
#endif  // UDPRECEIVER_H
