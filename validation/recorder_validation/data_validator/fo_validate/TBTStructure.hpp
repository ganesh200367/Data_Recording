#ifndef TCP_STRUCTURE_HPP
#define TCP_STRUCTURE_HPP

#include <cstdint>
#include <string>



#pragma pack(1)
struct StreamHeader {
  uint64_t localtimestamp;
  uint16_t msglength;
  uint16_t streamId;
  uint32_t seqNo;

};

struct OrderMessage {
  char messageType;   // 'N', 'M', or 'X' - Message Type
  uint64_t timestamp; // Time in nanoseconds from 01-Jan-1980 00:00:00
  double orderID;     // Day unique order reference number
  uint32_t token;     // Unique contract identifier
  char orderType;     // 'B' for Buy, 'S' for Sell
  uint32_t price;     // Price of the order (In Paise)
  uint32_t quantity;
  
};

struct TradeMessage {
  char messageType;
  uint64_t timestamp;
  double BuyorderID;
  double SellorderID;
  uint32_t token;
  uint32_t price;
  uint32_t TradeQuantity;
 
};

struct TCPResponse {
  StreamHeader msgheader;
  char messageType;
  char RequestStatus;
};


enum MessageType {
  Trade= 1, // Only OrderMessages
  Order = 2, // Only TradeMessages
  Both = 3   // Both OrderMessages and TradeMessages
};

// static_assert(sizeof(TCPResponse) == );

#pragma pack()

#endif