#pragma once

#include <arpa/inet.h>
#include <nlohmann/json.hpp>
#include <strings.h>
#include <vector>

using namespace std;

struct NSE_Configurations {
  std::string _derivativeType;
  std::string _iPAddress;
  std::string _secondaryEthInterface;
  uint16_t _secondaryPort;
  uint16_t _streamId;
  uint16_t _coreAffinity;
  std::string _outputPath;
};
struct NSE_RecorderSettings {
  std::vector<NSE_Configurations> _streams;
};
// NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(UDP_Capture_Settings, IPAddress,
// PrimaryEthInterface, PrimaryPort, EnableArbitration, StreamId, OutputPath,
// IsActive) NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(NSE_FeedRecorderSettings,
// UDPCaptureSettings, TCPCaptureSettings, ExchangeSimulatorSettings)

// only secondary
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(NSE_Configurations, _derivativeType,
                                   _iPAddress, _secondaryEthInterface,
                                   _secondaryPort, _streamId, _coreAffinity,
                                   _outputPath)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(NSE_RecorderSettings, _streams)
