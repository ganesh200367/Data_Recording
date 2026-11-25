#ifndef TCP_STRUCTURE_HPP
#define TCP_STRUCTURE_HPP

#include <cstdint>

using MessageLengthT  = uint16_t;
using SequenceNumberT = uint32_t;
using LocalTimeStampT = uint64_t;

#pragma pack(1)

struct StreamHeader {
    MessageLengthT  _msglength;
    uint16_t       _streamId;
    SequenceNumberT _seqNo;
};

struct OrderMessage {
    // LocalTimeStamp Localtimestamp;
    // StreamHeader headerMsg;
    char     _messageType;  // 'N', 'M', or 'X' - Message Type
    uint64_t _timestamp;    // Time in nanoseconds from 01-Jan-1980 00:00:00
    double   _orderID;      // Day unique order reference number
    uint32_t _token;        // Unique contract identifier
    char     _orderType;    // 'B' for Buy, 'S' for Sell
    uint32_t _price;        // Price of the order (In Paise)
    uint32_t _quantity;
};

struct TradeMessage {
    // LocalTimeStamp localtimestamp;
    // StreamHeader headerMsg;
    char     _messageType;
    uint64_t _timestamp;
    double   _buyorderID;
    double   _sellorderID;
    uint32_t _token;
    uint32_t _price;
    uint32_t _tradeQuantity;
};

struct TCPResponse {
    StreamHeader _msgheader;
    char         _messageType;
    char         _requestStatus;
};

struct RecoveryRequest {
    char     _messageType;
    uint16_t _streamID;
    uint32_t _startSeqNumber;
    uint32_t _endSeqNumber;
};
// static_assert(sizeof(RecoveryRequest) ==11 );

#pragma pack()

#endif