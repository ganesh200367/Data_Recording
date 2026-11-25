#ifndef EPOLLHANDLER_H
#define EPOLLHANDLER_H

#include "UDPReceiver.hpp"
#define MAX_EVENTS 2

class EpollHandler {
public:
  EpollHandler(UDPReceiver& primary_receiver_, UDPReceiver& secondary_receiver_);
  void Run();

private:
  UDPReceiver& _m_primary_udp_receiver;
  UDPReceiver& _m_secondary_udp_receiver;
};

#endif // EPOLLHANDLER_H
