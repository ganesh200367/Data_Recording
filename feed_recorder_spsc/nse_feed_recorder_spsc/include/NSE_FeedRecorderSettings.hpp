#pragma once

#include <cstdint>
#include <string>

struct NSE_Configurations {
    std::string _derivativeType;
    std::string _iPAddress;              // multicast group
    std::string _secondaryEthInterface;  // local interface IPv4 address
    uint16_t    _secondaryPort{};
    uint16_t    _streamId{};
    int         _coreAffinity{-1};        // receiver (producer) thread
    int         _writerCoreAffinity{-1};  // writer (consumer) thread
};
