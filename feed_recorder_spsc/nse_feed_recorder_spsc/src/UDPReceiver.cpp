#include "UDPReceiver.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {

// Layout of the SCM_TIMESTAMPING control message: [0] software, [1] deprecated, [2] raw hardware.
struct ScmTimestamping {
    timespec ts[3];
};

auto ToNs(const timespec &ts_) -> int64_t { return static_cast<int64_t>(ts_.tv_sec) * 1'000'000'000LL + ts_.tv_nsec; }

}  // namespace

UDPReceiver::UDPReceiver(std::string derivative_, std::string multicast_group_, std::string interface_ip_,
                         uint16_t port_, uint16_t stream_id_, const ReceiverOptions &options_,
                         SpscQueue<PacketSlot> &queue_, StreamStats &stats_)
    : _m_multicast_group(std::move(multicast_group_)),
      _m_interface_ip(std::move(interface_ip_)),
      _m_port(port_),
      _m_stream_id(stream_id_),
      _m_derivative(std::move(derivative_)),
      _m_options(options_),
      _m_queue(queue_),
      _m_stats(stats_) {}

UDPReceiver::~UDPReceiver() {
    if (_m_sockfd >= 0) close(_m_sockfd);
}

void UDPReceiver::SetupSocket() {
    const std::string name = _m_derivative + "_" + std::to_string(_m_stream_id);
    auto fail = [&](const std::string &what_) {
        throw std::runtime_error(name + ": " + what_ + ": " + std::strerror(errno));
    };

    _m_sockfd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_UDP);
    if (_m_sockfd < 0) fail("socket");

    int one = 1;
    if (setsockopt(_m_sockfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one)) < 0) fail("SO_REUSEADDR");

    // SO_RCVBUFFORCE ignores net.core.rmem_max (needs CAP_NET_ADMIN); fall back to the capped option.
    int rcvbuf = _m_options.socket_rcvbuf_bytes;
    if (setsockopt(_m_sockfd, SOL_SOCKET, SO_RCVBUFFORCE, &rcvbuf, sizeof(rcvbuf)) < 0 &&
        setsockopt(_m_sockfd, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf)) < 0) {
        fail("SO_RCVBUF");
    }
    int       actual = 0;
    socklen_t len    = sizeof(actual);
    getsockopt(_m_sockfd, SOL_SOCKET, SO_RCVBUF, &actual, &len);
    if (actual / 2 < rcvbuf) {  // kernel reports double the usable size
        std::cerr << "[WARN] " << name << ": socket receive buffer is " << actual / 2 << " bytes, wanted " << rcvbuf
                  << ". Run as root or raise net.core.rmem_max." << std::endl;
    }

    // Binding to the group address (not INADDR_ANY) keeps streams that share a port separate.
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(_m_port);
    if (inet_pton(AF_INET, _m_multicast_group.c_str(), &addr.sin_addr) != 1) {
        errno = EINVAL;
        fail("bad multicast address '" + _m_multicast_group + "'");
    }
    if (bind(_m_sockfd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) fail("bind");

    ip_mreq mreq{};
    mreq.imr_multiaddr = addr.sin_addr;
    if (inet_pton(AF_INET, _m_interface_ip.c_str(), &mreq.imr_interface) != 1) {
        errno = EINVAL;
        fail("bad interface address '" + _m_interface_ip + "'");
    }
    if (setsockopt(_m_sockfd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) < 0) fail("IP_ADD_MEMBERSHIP");

    std::string error;
    if (!EnableSocketTimestamping(_m_sockfd, _m_options.timestamp_source, error)) {
        throw std::runtime_error(name + ": " + error);
    }

    for (int i = 0; i < kBatch; ++i) {
        _m_iov[i] = {_m_packets[i], kPacketBufSize};
        _m_msgs[i] = {};
        _m_msgs[i].msg_hdr.msg_iov    = &_m_iov[i];
        _m_msgs[i].msg_hdr.msg_iovlen = 1;
    }
}

void UDPReceiver::Run(const std::atomic<bool> &stop_flag_) {
    pollfd pfd{_m_sockfd, POLLIN, 0};

    while (!stop_flag_.load(std::memory_order_relaxed)) {
        // recvmmsg overwrites msg_controllen / msg_flags, so reset them every call.
        for (int i = 0; i < kBatch; ++i) {
            _m_msgs[i].msg_hdr.msg_control    = _m_control[i];
            _m_msgs[i].msg_hdr.msg_controllen = kControlSize;
            _m_msgs[i].msg_hdr.msg_flags      = 0;
        }

        int count = recvmmsg(_m_sockfd, _m_msgs, kBatch, MSG_DONTWAIT, nullptr);
        if (count > 0) {
            for (int i = 0; i < count; ++i) HandlePacket(_m_msgs[i], _m_packets[i]);
            _m_queue.Publish();  // one release-store per batch hands the packets to the writer
            continue;
        }
        if (count < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            std::cerr << "[ERROR] " << _m_derivative << "_" << _m_stream_id << ": recvmmsg: " << std::strerror(errno)
                      << std::endl;
        }
        if (!_m_options.busy_poll) poll(&pfd, 1, 100);
    }
    _m_queue.Publish();
    _m_stats.receiver_done.store(true, std::memory_order_release);  // writer drains the rest and exits
}

auto UDPReceiver::PickTimestamp(const msghdr &hdr_, bool &from_nic_) -> uint64_t {
    int64_t hw = 0;
    int64_t sw = 0;
    for (cmsghdr *c = CMSG_FIRSTHDR(const_cast<msghdr *>(&hdr_)); c != nullptr;
         c = CMSG_NXTHDR(const_cast<msghdr *>(&hdr_), c)) {
        if (c->cmsg_level != SOL_SOCKET) continue;
        if (c->cmsg_type == SCM_TIMESTAMPING) {
            ScmTimestamping stamps{};
            std::memcpy(&stamps, CMSG_DATA(c), sizeof(stamps));
            sw = ToNs(stamps.ts[0]);
            hw = ToNs(stamps.ts[2]);
        } else if (c->cmsg_type == SO_RXQ_OVFL) {  //socket receive buffer overflowing
            uint32_t drops = 0;
            std::memcpy(&drops, CMSG_DATA(c), sizeof(drops));
            if (drops != _m_last_kernel_drop_count) {
                Bump(_m_stats.kernel_drops, drops - _m_last_kernel_drop_count);
                _m_last_kernel_drop_count = drops;
            }
        }
    }

    int64_t chosen = 0;
    if (_m_options.timestamp_source == TimestampSource::Hardware && hw != 0) {
        chosen   = hw + _m_options.hw_timestamp_offset_ns;
        from_nic_ = true;
        if (!_m_checked_hw_clock) {
            _m_checked_hw_clock = true;
            const int64_t skew  = chosen - RealtimeNs();
            if (skew > 1'000'000'000LL || skew < -1'000'000'000LL) {
                std::cerr << "[WARN] " << _m_derivative << "_" << _m_stream_id << ": NIC clock differs from system clock by "
                          << skew / 1'000'000 << " ms. Sync the PHC (ptp4l/phc2sys) or set hw_timestamp_offset_ns."
                          << std::endl;
            }
        }
        return ToRecorderTimestamp(chosen);
    }

    if (_m_options.timestamp_source == TimestampSource::Hardware && !_m_warned_no_hw) {
        _m_warned_no_hw = true;
        std::cerr << "[WARN] " << _m_derivative << "_" << _m_stream_id
                  << ": packet arrived without a NIC timestamp, using kernel/system time instead" << std::endl;
    }
    from_nic_ = false;
    chosen = sw != 0 ? sw : RealtimeNs();
    return ToRecorderTimestamp(chosen);
}

void UDPReceiver::HandlePacket(const mmsghdr &msg_, const char *data_) {
    bool           from_nic  = false;
    const uint64_t timestamp = PickTimestamp(msg_.msg_hdr, from_nic);
    const unsigned nbytes    = msg_.msg_len;

    if ((msg_.msg_hdr.msg_flags & MSG_TRUNC) != 0 || nbytes < sizeof(StreamHeader)) {
        Bump(_m_stats.bad_packets);
        return;
    }
    StreamHeader header{};
    std::memcpy(&header, data_, sizeof(header));

    if (!IsValidMessageLength(header._msglength) || header._msglength != nbytes) {
        Bump(_m_stats.bad_packets);
        return;
    }

    if (header._sequenceNumber > _m_stats.max_sequence_seen.load(std::memory_order_relaxed)) {
        _m_stats.max_sequence_seen.store(header._sequenceNumber, std::memory_order_relaxed);
    }

    PacketSlot *slot = _m_queue.Reserve();
    if (slot == nullptr) {
        // Writer is too far behind. The packet is not written; the writer sees the sequence jump on the
        // next packet that does get through and logs the range to the missing log for recovery.
        Bump(_m_stats.queue_drops);
        if (!_m_queue_full) {
            _m_queue_full = true;
            std::cerr << "[WARN] " << _m_derivative << "_" << _m_stream_id << ": SPSC queue full ("
                      << _m_queue.Capacity() << " slots), dropping from seq " << header._sequenceNumber
                      << " - writer cannot keep up (slow disk?)" << std::endl;
        }
        return;
    }
    if (_m_queue_full) {
        _m_queue_full = false;
        std::cerr << "[INFO] " << _m_derivative << "_" << _m_stream_id << ": SPSC queue has space again at seq "
                  << header._sequenceNumber << std::endl;
    }
    slot->timestamp = timestamp;
    slot->length    = header._msglength;
    slot->from_nic  = from_nic ? 1 : 0;
    std::memcpy(slot->data, data_, header._msglength);
    _m_queue.Commit();
    Bump(_m_stats.packets_received);
}
