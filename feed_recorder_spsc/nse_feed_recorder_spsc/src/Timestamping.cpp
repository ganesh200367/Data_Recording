#include "Timestamping.hpp"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <linux/net_tstamp.h>
#include <linux/sockios.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

auto ParseTimestampSource(const std::string &value_) -> TimestampSource {
    if (value_ == "hardware") return TimestampSource::Hardware;
    if (value_ == "software") return TimestampSource::Software;
    if (value_ == "system") return TimestampSource::System;
    throw std::invalid_argument("timestamp_source must be \"hardware\", \"software\" or \"system\", got \"" + value_ +
                                "\"");
}

auto ToString(TimestampSource source_) -> const char * {
    switch (source_) {
        case TimestampSource::Hardware: return "hardware";
        case TimestampSource::Software: return "software";
        case TimestampSource::System: return "system";
    }
    return "?";
}

auto InterfaceNameForAddress(const std::string &ipv4_) -> std::string {
    in_addr wanted{};
    if (inet_pton(AF_INET, ipv4_.c_str(), &wanted) != 1) return "";

    ifaddrs *list = nullptr;
    if (getifaddrs(&list) != 0) return "";

    std::string name;
    for (ifaddrs *it = list; it != nullptr; it = it->ifa_next) {
        if (it->ifa_addr == nullptr || it->ifa_addr->sa_family != AF_INET) continue;
        const auto *addr = reinterpret_cast<const sockaddr_in *>(it->ifa_addr);
        if (addr->sin_addr.s_addr == wanted.s_addr) {
            name = it->ifa_name;
            break;
        }
    }
    freeifaddrs(list);
    return name;
}

auto EnableNicRxHardwareTimestamping(const std::string &interface_name_, std::string &error_) -> bool {
    if (interface_name_.empty() || interface_name_.size() >= IFNAMSIZ) {
        error_ = "invalid interface name '" + interface_name_ + "'";
        return false;
    }

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        error_ = std::string("socket: ") + std::strerror(errno);
        return false;
    }

    hwtstamp_config config{};
    ifreq           request{};
    std::strncpy(request.ifr_name, interface_name_.c_str(), IFNAMSIZ - 1);
    request.ifr_data = reinterpret_cast<char *>(&config);

    // Read the current setting first so TX timestamping (used by ptp4l) is left as it is.
    const bool have_current = ioctl(fd, SIOCGHWTSTAMP, &request) == 0;
    if (have_current && config.rx_filter == HWTSTAMP_FILTER_ALL) {
        close(fd);
        return true;  // already on
    }
    if (!have_current) {
        config         = {};
        config.tx_type = HWTSTAMP_TX_OFF;
    }

    config.flags     = 0;
    config.rx_filter = HWTSTAMP_FILTER_ALL;
    if (ioctl(fd, SIOCSHWTSTAMP, &request) != 0) {
        error_ = std::string("SIOCSHWTSTAMP on ") + interface_name_ + ": " + std::strerror(errno) +
                 (errno == EPERM ? " (run as root / CAP_NET_ADMIN)" : "");
        close(fd);
        return false;
    }
    close(fd);

    // Some drivers silently pick a narrower filter (e.g. PTP-only); that is useless for market data.
    if (config.rx_filter != HWTSTAMP_FILTER_ALL) {
        error_ = interface_name_ + " does not support hardware timestamping of all received packets (driver chose rx_filter=" +
                 std::to_string(config.rx_filter) + ")";
        return false;
    }
    return true;
}

auto EnableSocketTimestamping(int sockfd_, TimestampSource source_, std::string &error_) -> bool {
    // Kernel socket-buffer overflow counter, delivered with each datagram. Lets us tell local drops
    // (our server too slow / rcvbuf too small) apart from gaps that already existed on the wire.
    int one = 1;
    if (setsockopt(sockfd_, SOL_SOCKET, SO_RXQ_OVFL, &one, sizeof(one)) != 0) {
        error_ = std::string("SO_RXQ_OVFL: ") + std::strerror(errno);
        return false;
    }

    if (source_ == TimestampSource::System) return true;

    int flags = SOF_TIMESTAMPING_RX_SOFTWARE | SOF_TIMESTAMPING_SOFTWARE;
    if (source_ == TimestampSource::Hardware) {
        flags |= SOF_TIMESTAMPING_RX_HARDWARE | SOF_TIMESTAMPING_RAW_HARDWARE;
    }
    if (setsockopt(sockfd_, SOL_SOCKET, SO_TIMESTAMPING, &flags, sizeof(flags)) != 0) {
        error_ = std::string("SO_TIMESTAMPING: ") + std::strerror(errno);
        return false;
    }
    return true;
}
