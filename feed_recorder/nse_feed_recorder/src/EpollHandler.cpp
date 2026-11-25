#include "../include/EpollHandler.hpp"
#include <sys/epoll.h>
#include <unistd.h>

EpollHandler::EpollHandler(UDPReceiver &primary_receiver_,
                           UDPReceiver &secondary_receiver_)
    : _m_primary_udp_receiver(primary_receiver_),
      _m_secondary_udp_receiver(secondary_receiver_) {}

void EpollHandler::Run() {
  _m_primary_udp_receiver.SetupSocket();
  _m_secondary_udp_receiver.SetupSocket();

  int epollFd = epoll_create1(0);
  if (epollFd == -1) {
    perror("epoll_create1");
    exit(EXIT_FAILURE);
  }

  struct epoll_event event {};
  struct epoll_event events[MAX_EVENTS];
  event.events = EPOLLIN;

  event.data.fd = _m_primary_udp_receiver.GetSockfd();
  if (epoll_ctl(epollFd, EPOLL_CTL_ADD, _m_primary_udp_receiver.GetSockfd(),
                &event) == -1) {
    perror("epoll_ctl: _m_primary_udp_receiver1");
    exit(EXIT_FAILURE);
  }

  event.data.fd = _m_secondary_udp_receiver.GetSockfd();
  if (epoll_ctl(epollFd, EPOLL_CTL_ADD, _m_secondary_udp_receiver.GetSockfd(),
                &event) == -1) {
    perror("epoll_ctl: _m_secondary_udp_receiver2");
    exit(EXIT_FAILURE);
  }

  while (true) {
    int nfds = epoll_wait(epollFd, events, MAX_EVENTS, 0);
    if (nfds == -1) {
      perror("epoll_wait");
      exit(EXIT_FAILURE);
    }

    for (int n = 0; n < nfds; ++n) {
      if ((events[n].events & EPOLLIN) != 0U) {
        if (events[n].data.fd == _m_primary_udp_receiver.GetSockfd()) {
          _m_primary_udp_receiver.HandleReceive(true);
        } else if (events[n].data.fd == _m_secondary_udp_receiver.GetSockfd()) {
          _m_secondary_udp_receiver.HandleReceive(false);
        }
      }
    }
  }

  close(epollFd);
}
