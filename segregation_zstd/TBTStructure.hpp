#ifndef TCP_STRUCTURE_HPP
#define TCP_STRUCTURE_HPP

#include <cstdint>
#include <string>
#include <iomanip>
#include <iostream>
#include <map>
#include <queue>

using MessageLength = uint16_t;
using SequenceNumber = uint32_t;
using LocalTimeStamp = uint64_t;

#pragma pack(1)
struct StreamHeader {
  LocalTimeStamp localtimestamp;
  MessageLength msglength;
  uint16_t streamId;
  SequenceNumber seqNo;
 
  std::string to_string() const {
    std::ostringstream oss;
    oss  << "MessageLength " << msglength << ", "
        << "Sequence Number " << seqNo << ", ";

    return oss.str();
  }
};

struct NSEHeader {
  MessageLength msglength;
  uint16_t streamId;
  SequenceNumber seqNo;
  
  std::string to_string() const {
    std::ostringstream oss;
    oss  << "MessageLength " << msglength << ", "
        << "Sequence Number " << seqNo << ", ";

    return oss.str();
  }
};
static_assert(sizeof(NSEHeader)==8);
struct OrderMessage {
 // Time in nanoseconds from 01-Jan-1980 00:00:00
  char messageType;
  uint64_t timestamp;
  double orderID;     // Day unique order reference number
  uint32_t token;     // Unique contract identifier
  char orderType;     // 'B' for Buy, 'S' for Sell
  uint32_t price;     // Price of the order (In Paise)
  uint32_t quantity;
  std::string to_string() const {
    std::ostringstream oss;
    oss  << "Order ID: " << orderID << ", "
        << "Token: " << token << ", "
        << "Order Type: " << orderType << ", "
        << "Price: " << price << ", "
        << "Quantity: " << quantity << "\n";
    return oss.str();
  }
};

struct TradeMessage {
  char messageType;
  uint64_t timestamp;
  double BuyorderID;
  double SellorderID;
  uint32_t token;
  uint32_t price;
  uint32_t TradeQuantity;
  std::string to_string() const {
    std::ostringstream oss;
    oss << "BuyOrder ID: " << BuyorderID << ", "
        << "SellOrder ID: " << SellorderID << ", "
        << "Token: " << token << ", "
        << "Price: " << price << ", "
        << "Quantity: " << TradeQuantity << "\n";
    return oss.str();
  }
};

struct TickCounter{
   uint32_t order_tick{};
   uint32_t trade_tick{};
   int64_t total_traded_qty{};
};


struct Orderbook {
  uint32_t token;
std::string Timestamp;
  double Bidprice;
  double Askprice;
  uint32_t BidQuantity;
  uint32_t AskQuantity;
  double LastTradedPrice;
  uint32_t LastTradedQuantity;

    std::string to_csv_row() const {
        std::ostringstream oss;
        oss << Timestamp << ","
            << Bidprice << ","
            << BidQuantity << ","
            << Askprice << ","
            << AskQuantity << ","
            << LastTradedPrice << ","
            << LastTradedQuantity;
        return oss.str();
    }

    static std::string csv_header() {
        return "Time,BidP,BidQ,AskP,AskQ,LTP,LTQ";
    }
};
struct StreamToken {
    uint16_t stream_id;
    uint32_t token;
};


struct TokenData {
  std::string token_file;
};
#pragma pack()

#endif