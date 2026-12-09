// Token-wise segregation for zstd merge output.
//
// Same as segregation/new_token.cpp, except the input is the merge file written by merge_zstd:
//   <tbt_file_path>/<date>/merge/<TYPE>_merge_<stream>.bin.zst   (or the plain .bin, if merge ran
//   with "compression": "none").
// Output is unchanged: one <token>.gz per token (NSEHeader + message), and a
// <date>_<stream>.csv of token,order_ticks,trade_ticks,total_traded_qty.

#include "TBTStructure.hpp"
#include "ZstdFile.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <zlib.h>

using nlohmann::json;
namespace fs = std::filesystem;

// Opens (on first use) the <token>.gz file for a token. Returns nullptr if it cannot be created.
static gzFile TokenFile(std::map<uint32_t, gzFile> &tokenFileMap, uint32_t token,
                        const std::string &output_dir) {
  auto it = tokenFileMap.find(token);
  if (it != tokenFileMap.end())
    return it->second;

  std::string filename = output_dir + std::to_string(token) + ".gz";
  gzFile new_gzfile = gzopen(filename.c_str(), "wb1");
  if (!new_gzfile) {
    perror("gzopen failed"); // shows OS-level reason
    std::cerr << "Failed to open new compressed file: " << filename << std::endl;
    return nullptr;
  }
  tokenFileMap[token] = new_gzfile;
  return new_gzfile;
}

static void WriteTick(gzFile file, const NSEHeader &nseheader, const void *message,
                      unsigned size) {
  gzwrite(file, &nseheader, sizeof(NSEHeader));
  gzwrite(file, message, size);
  gzflush(file, Z_SYNC_FLUSH);
}

void ProcessCompressedFromStart(const std::string &tbt_file, FileFormat format,
                                const std::string &output_dir,
                                const std::string &shared_file) {
  InputFile input;
  if (!input.open(tbt_file, format)) {
    std::cerr << "Failed to open input file: " << tbt_file << std::endl;
    return;
  }
  std::map<uint32_t, gzFile> tokenFileMap;
  std::map<uint32_t, TickCounter> TokenTickCount;

  std::ofstream out(shared_file, std::ios::app);
  std::vector<char> skip;

  while (true) {
    StreamHeader header;
    if (!input.read(reinterpret_cast<char *>(&header), sizeof(header)))
      break; // End of file

    NSEHeader nseheader;
    nseheader.msglength = header.msglength;
    nseheader.streamId = header.streamId;
    nseheader.seqNo = header.seqNo;

    if (header.msglength == 38) {
      OrderMessage order;
      if (!input.read(reinterpret_cast<char *>(&order), sizeof(order))) {
        std::cerr << "Error: input ends inside an order message" << std::endl;
        break;
      }
      gzFile file = TokenFile(tokenFileMap, order.token, output_dir);
      if (!file)
        continue;
      WriteTick(file, nseheader, &order, sizeof(order));
      ++TokenTickCount[order.token].order_tick;

    } else if (header.msglength == 45) {
      TradeMessage trade;
      if (!input.read(reinterpret_cast<char *>(&trade), sizeof(trade))) {
        std::cerr << "Error: input ends inside a trade message" << std::endl;
        break;
      }
      gzFile file = TokenFile(tokenFileMap, trade.token, output_dir);
      if (!file)
        continue;
      if (trade.messageType == 'T' || trade.messageType == 'K') {
        TokenTickCount[trade.token].total_traded_qty += trade.TradeQuantity;
      } else if (trade.messageType == 'C') {
        TokenTickCount[trade.token].total_traded_qty -= trade.TradeQuantity;
      }
      WriteTick(file, nseheader, &trade, sizeof(trade));
      ++TokenTickCount[trade.token].trade_tick;

    } else {
      // Skip other messages
      skip.resize(header.msglength);
      if (!input.read(skip.data(), header.msglength))
        break;
    }
  }

  for (auto &[token, stream] : tokenFileMap) {
    if (stream) {
      gzclose(stream);
    }
    out << token << "," << TokenTickCount[token].order_tick << ","
        << TokenTickCount[token].trade_tick << ","
        << TokenTickCount[token].total_traded_qty << std::endl;
  }
  input.close();
}

int main(int argc, char *argv[]) {
  if (argc < 4) {
    std::cerr << "Usage: " << argv[0] << " <YYYYMMDD> <STREAM> <CONFIG_FILE>\n";
    return 1;
  }

  std::string date = argv[1];
  std::string stream = argv[2];
  std::string configFilePath = argv[3];

  std::ifstream configFile(configFilePath);
  if (!configFile || configFile.peek() == std::ifstream::traits_type::eof()) {
    std::cerr << "File is missing or empty" << std::endl;
    return 1;
  }
  json config;
  configFile >> config;

  std::cout << "Date passed: " << date << "\n";

  std::string base_tbt_path = config["tbt_file_path"];
  std::string derivative_type = config["derivative_type"];
  std::string date_input_dir;
  if(derivative_type=="FO"){
      
     date_input_dir = base_tbt_path +"/FAO/" + date + "/";
  
  }
  else {
   
    date_input_dir = base_tbt_path +"/"+derivative_type +"/" + date + "/";
   
  }
  std::string bin_file = date_input_dir+ "/"+ derivative_type +
                         "_merge_" + stream + ".bin";

  if (!fs::exists(date_input_dir)) {
    std::cerr << "Directory does not exist: " << date_input_dir << "\n";
    return 1;
  }

  // Picks <bin_file>.zst, or the plain <bin_file>.
  std::string tbt_file;
  FileFormat format;
  std::string error;
  if (!ResolveInput(bin_file, tbt_file, format, error)) {
    std::cerr << "Error: TBT file: " << error << std::endl;
    return 1;
  }
  std::cout << "TBT file exists (" << ToString(format) << "): " << tbt_file << std::endl;

  int year = std::stoi(date.substr(0, 4));
  int month = std::stoi(date.substr(4, 2));
  int day = std::stoi(date.substr(6, 2));
  std::string output_base_directory = config["base_output_directory"];

  std::string output_dir = output_base_directory +"/"+ std::to_string(year) + "/" +
                           std::to_string(month) + "/" + std::to_string(day) + "/";
  std::string shared_base_directory = config["shared_base_directory"];
  std::string shared_file_dir = shared_base_directory + date;

  try {
    fs::create_directories(output_dir);
    fs::create_directories(shared_file_dir);
  } catch (const fs::filesystem_error &e) {
    std::cerr << "Filesystem error: " << e.what() << '\n';
    return 1;
  }

  std::cout << "Processing Stream ID: " << stream << std::endl;
  std::string shared_file = shared_file_dir + "/" + date + "_" + stream + ".csv";

  try {
    ProcessCompressedFromStart(tbt_file, format, output_dir, shared_file);
  } catch (const std::bad_alloc &e) {
    std::cerr << "Memory allocation failed for Stream ID: " << stream << std::endl;
    std::cerr << "Exception message: " << e.what() << std::endl;
    return 1;
  }

  std::cout << "All streams processed successfully!" << std::endl;
  return 0;
}
