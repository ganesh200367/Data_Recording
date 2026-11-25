#include "../include/UDPReceiver.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>

#include <cstdint>
#include <cstring>
#include <iostream>
#include <utility>

// using std::string;

UDPReceiver::UDPReceiver(std::string derivative_, std::string multicast_group_, std::string network_interface_,
                         uint16_t port_, uint16_t stream_id_, FileWriter &file_writer_)
    : _m_multicast_group(std::move(multicast_group_)),
      _m_network_interface(std::move(network_interface_)),
      _m_port(port_),
      _m_stream_id(stream_id_),
      _m_derivative(std::move(derivative_)),
      _m_file_writer(file_writer_) {}

void UDPReceiver::SetupSocket() {
    _m_sockfd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (_m_sockfd < 0) {
        perror("socket");
        exit(1);
    }

    uint32_t reuse = 1;
    if (setsockopt(_m_sockfd, SOL_SOCKET, SO_REUSEADDR, &reuse,
                   sizeof(reuse)) <  // allowing the socket to reuse local addresses (useful for quickly restarting
                                     // servers that bind to the same port).
        0) {
        perror("setsockopt");
        exit(1);
    }

    struct sockaddr_in addr{};
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = inet_addr(_m_multicast_group.c_str());
    addr.sin_port        = htons(_m_port);

    if (bind(_m_sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        exit(1);
    }

    struct ip_mreq mreq{};
    mreq.imr_multiaddr.s_addr = inet_addr(_m_multicast_group.c_str());
    // mreq.imr_interface.s_addr = htonl(INADDR_ANY);
    // mreq.imr_interface.s_addr = inet_addr("172.25.100.107");
    mreq.imr_interface.s_addr = inet_addr(_m_network_interface.c_str());
    if (setsockopt(_m_sockfd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq,  // to join multicast group
                   sizeof(mreq)) < 0) {
        perror("setsockopt");
        exit(1);
    }

    constexpr uint64_t recvBufferSize = 16UL * 1024 * 1024;
    if (setsockopt(_m_sockfd, SOL_SOCKET, SO_RCVBUF, &recvBufferSize,  // to set buffer size
                   sizeof(recvBufferSize)) < 0) {
        std::cout << "Unable to set buffer size of socket num = " << _m_stream_id << "error!!!";
        close(_m_sockfd);
        std::exit(EXIT_FAILURE);
    }

    if (fcntl(_m_sockfd, F_SETFL, O_NONBLOCK) < 0) {
        std::cout << "Failed to set non blocking option to fd :" << _m_sockfd << std::endl;
    }
}

void UDPReceiver::HandleReceive(bool is_primary_) {
    uint16_t dataLength = 45;
    char     data[dataLength];

    long nbytes = recv(_m_sockfd, data, dataLength, 0);

    if (nbytes < 0) {
        perror("recv");
        exit(1);
    }
    if (nbytes == 45 || nbytes == 38) {
        auto *receivebuffer = reinterpret_cast<StreamHeader *>(data);

        uint16_t messageLength         = receivebuffer->_msglength;
        uint32_t currentSequenceNumber = receivebuffer->_sequenceNumber;

        if (is_primary_) {
            if (messageLength == 38 || messageLength == 45) {
                _m_file_writer.WriteMessage(currentSequenceNumber, data, messageLength, _m_stream_id, _m_derivative);
            }
        }
    }
   
}

auto UDPReceiver::GetSockfd() const -> int { return _m_sockfd; }





