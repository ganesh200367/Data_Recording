
#include "TBTStructure.hpp"
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <nlohmann/json.hpp>
#include <ostream>
#include <queue>
#include <set>
#include <thread>
#include <unistd.h>
#include <vector>
#include <zlib.h>
// #include "Thread.hpp"
using nlohmann::json;
namespace fs = std::filesystem;
// Function to read JSON and parse stream-to-token mapping

std::chrono::system_clock::time_point custom_epoch_1980 =
    std::chrono::system_clock::time_point{} +
    std::chrono::seconds(315532800); // Seconds from 1970 to 1980

std::string formatMyNanosFrom1980(uint64_t nanos) {
  // Calculate the duration from the custom epoch in nanoseconds
  auto duration_since_1980 = std::chrono::nanoseconds(nanos);

  // Calculate the time point based on the custom epoch
  auto time_point = custom_epoch_1980 + duration_since_1980;

  // Adjust for IST (Indian Standard Time) by adding 5 hours and 30 minutes
  auto ist_offset = std::chrono::hours(5) + std::chrono::minutes(30);
  time_point -= ist_offset;

  std::time_t time_t_format = std::chrono::system_clock::to_time_t(time_point);

  std::ostringstream oss;
  oss << std::put_time(std::localtime(&time_t_format), "%H:%M:%S");

  return oss.str();
}

void ProcessCompressedFromStart(const std::string &tbt_file,
                                std::string output_dir,
                                std::string &shared_file) {
  gzFile gzfile = gzopen(tbt_file.c_str(), "rb");
  if (!gzfile) {
    std::cerr << "Failed to open compressed file: " << tbt_file << std::endl;
    return;
  }
  std::map<uint32_t, gzFile> tokenFileMap;
  std::map<uint32_t, TickCounter> TokenTickCount;

  std::ofstream out(shared_file, std::ios::app);

  std::mutex data_mutex;

  while (true) {
    StreamHeader header;
    char buf[sizeof(header)];
    int bytes_read = gzread(gzfile, buf, sizeof(header));

    if (bytes_read == 0) // End of file
      break;

    if (bytes_read < sizeof(header)) {
      std::cerr << "Error reading StreamHeader. Bytes read: " << bytes_read
                << std::endl;
      break;
    }

    auto *headerbuffer = reinterpret_cast<StreamHeader *>(buf);
    // std::cout<<headerbuffer->to_string()<<std::endl;
    NSEHeader nseheader;
    nseheader.msglength = headerbuffer->msglength;
    nseheader.streamId = headerbuffer->streamId;
    nseheader.seqNo = headerbuffer->seqNo;
    // sleep(1);
    if (headerbuffer->msglength == 38) {
      OrderMessage ordermessage;
      char buf[sizeof(ordermessage)];
      gzread(gzfile, buf, sizeof(ordermessage));
      auto *orderbuffer = reinterpret_cast<OrderMessage *>(buf);

      auto it = tokenFileMap.find(orderbuffer->token);
      // std::cout << orderbuffer->to_string() << std::endl;

      if (it != tokenFileMap.end()) {

        // if (orderbuffer->token == 35006)
        {
          std::lock_guard<std::mutex> lock(data_mutex);

          gzwrite(tokenFileMap[orderbuffer->token],
                  reinterpret_cast<char *>(&nseheader), sizeof(NSEHeader));

          gzwrite(tokenFileMap[orderbuffer->token],
                  reinterpret_cast<char *>(orderbuffer), sizeof(ordermessage));
          gzflush(tokenFileMap[orderbuffer->token], Z_SYNC_FLUSH);
        }
        ++TokenTickCount[orderbuffer->token].order_tick;

      } else {
        std::string filename =
            output_dir + std::to_string(orderbuffer->token) + ".gz";
        gzFile new_gzfile = gzopen(filename.c_str(), "wb1");
        if (!new_gzfile) {
          perror("gzopen failed"); // shows OS-level reason
          std::cerr << "Failed to open new compressed file: " << filename
                    << std::endl;
          continue;
        }

        tokenFileMap[orderbuffer->token] = new_gzfile;

        {
          std::lock_guard<std::mutex> lock(data_mutex);

          if (!tokenFileMap[orderbuffer->token]) {
            std::cerr << "Error: gzip file is not open!" << std::endl;
            return;
          }
          gzwrite(new_gzfile, reinterpret_cast<char *>(&nseheader),
                  sizeof(NSEHeader));
          gzwrite(new_gzfile, reinterpret_cast<char *>(orderbuffer),
                  sizeof(ordermessage));
          gzflush(new_gzfile, Z_SYNC_FLUSH);
        }
        ++TokenTickCount[orderbuffer->token].order_tick;
      }
    } else if (headerbuffer->msglength == 45) {
      TradeMessage trademsg;
      char buf[sizeof(trademsg)];
      gzread(gzfile, buf, sizeof(trademsg));
      auto *tradebuffer = reinterpret_cast<TradeMessage *>(buf);

      auto it = tokenFileMap.find(tradebuffer->token);
      // std::cout<<tradebuffer->to_string()<<std::endl;

      if (it != tokenFileMap.end()) {
        if (tradebuffer->messageType == 'T' ||
            tradebuffer->messageType == 'K') {
          TokenTickCount[tradebuffer->token].total_traded_qty +=
              tradebuffer->TradeQuantity;
        } else if (trademsg.messageType == 'C') {
          TokenTickCount[tradebuffer->token].total_traded_qty -=
              tradebuffer->TradeQuantity;
        }

        {
          std::lock_guard<std::mutex> lock(data_mutex);

          gzwrite(tokenFileMap[tradebuffer->token],
                  reinterpret_cast<char *>(&nseheader), sizeof(NSEHeader));

          gzwrite(tokenFileMap[tradebuffer->token],
                  reinterpret_cast<char *>(tradebuffer), sizeof(TradeMessage));
          gzflush(tokenFileMap[tradebuffer->token], Z_SYNC_FLUSH);

          /* code */
        }
        ++TokenTickCount[tradebuffer->token].trade_tick;
      } else {

        std::string filename =
            output_dir + "/" + std::to_string(tradebuffer->token) + ".gz";
        gzFile new_gzfile = gzopen(filename.c_str(), "wb1");
        if (!new_gzfile) {
          perror("gzopen failed"); // shows OS-level reason
          std::cerr << "Failed to open new compressed file: " << filename
                    << std::endl;
          continue;
        }
        if (tradebuffer->messageType == 'T' ||
            tradebuffer->messageType == 'K') {
          TokenTickCount[tradebuffer->token].total_traded_qty +=
              tradebuffer->TradeQuantity;
        } else if (trademsg.messageType == 'C') {
          TokenTickCount[tradebuffer->token].total_traded_qty -=
              tradebuffer->TradeQuantity;
        }
        tokenFileMap[tradebuffer->token] = new_gzfile;
        std::lock_guard<std::mutex> lock(data_mutex);

        gzwrite(new_gzfile, reinterpret_cast<char *>(&nseheader),
                sizeof(NSEHeader));
        gzwrite(new_gzfile, reinterpret_cast<char *>(tradebuffer),
                sizeof(TradeMessage));
        gzflush(new_gzfile, Z_SYNC_FLUSH);

        ++TokenTickCount[tradebuffer->token].trade_tick;
      }
    }

    else {
      gzseek(gzfile, headerbuffer->msglength,
             SEEK_CUR); // Skip invalid messages
    }
    //   }
  }
  std::lock_guard<std::mutex> lock(data_mutex);
  for (auto &[token, stream] : tokenFileMap) {
    if (stream) {      // Check if gzFile is valid
      gzclose(stream); // Correct way to close a gzFile
    }
    out << token << "," << TokenTickCount[token].order_tick << "," << TokenTickCount[token].trade_tick << "," << TokenTickCount[token].total_traded_qty << std::endl;
  }
  gzclose(gzfile);
}

// Main function to manage threads
int main(int argc, char *argv[]) {
  if (argc < 4) {
    std::cerr << "Usage: " << argv[0] << " <YYMMDD> <STREAM> <CONFIG_FILE>\n";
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
  if (!configFile) {
    std::cerr << "Failed to open config.json\n";
  }
  json config;
  configFile >> config;

  std::cout << "Date passed: " << date << "\n";

  std::vector<std::thread> threads;

  std::string base_tbt_path = config["tbt_file_path"];
  std::string derivative_type = config["derivative_type"];
  std::string date_input_dir;
  std::string tbt_file;

  if (derivative_type == "FO") {
    tbt_file =
        base_tbt_path + "/" + date + "/merge/FO_merge_" + stream + ".bin.gz";
    date_input_dir = base_tbt_path +"/" + date +"/";
  } else {
    tbt_file = base_tbt_path + "/" + date + "/merge/" + derivative_type +
               "_merge_" + stream + ".bin.gz";
    date_input_dir = base_tbt_path + "/" + date + "/";
  }
  if (!fs::exists(date_input_dir)) {
    std::cerr << "Directory does not exist: " << date_input_dir << "\n";
    return 1;
  }

  if (std::filesystem::exists(tbt_file)) {
    std::cout << "TBT file exists." << std::endl;
  } else {
    std::cerr << "Error: TBT file does not exist: " << tbt_file << std::endl;
    // Skip this iteration if the file does not exist
  }

  int year = std::stoi(date.substr(0, 4));
  int month = std::stoi(date.substr(4, 2));
  int day = std::stoi(date.substr(6, 2));
  std::string output_base_directory = config["base_output_directory"];

  // Construct the directory path
  std::string out_dir = output_base_directory + std::to_string(year) + "/" +
                        std::to_string(month) + "/" + std::to_string(day);
  std::string shared_base_directory = config["shared_base_directory"];
  std::string shared_file_dir = shared_base_directory + date;
  std::string output_dir = out_dir + "/";
  fs::create_directories(output_dir);

  if (!fs::exists(output_dir)) {
    if (fs::create_directory(output_dir)) {
      if (!fs::exists(output_dir)) {
        if (fs::create_directory(output_dir)) {
          std::cout << "Directory created: " << output_dir << "\n";
        } else {
          std::cerr << "Failed to create directory: " << output_dir << "\n";
          return 1;
        }
      }
      std::cout << "Directory created: " << output_dir << "\n";
    } else {
      std::cerr << "Failed to create directory: " << output_dir << "\n";
      return 1;
    }
  }
  try {
    if (!fs::exists(shared_file_dir)) {
      if (fs::create_directories(shared_file_dir)) {
        std::cout << "Directory created: " << shared_file_dir << "\n";
      } else {
        std::cerr << "Failed to create directory: " << shared_file_dir << "\n";
        return 1;
      }
    } else {
      std::cout << "Directory already exists: " << shared_file_dir << "\n";
    }
  } catch (const fs::filesystem_error &e) {
    std::cerr << "Filesystem error: " << e.what() << '\n';
    return 1;
  }

  if (std::filesystem::exists(tbt_file)) {
    std::cout << "TBT file exists." << std::endl;
  } else {
    std::cerr << "Error: TBT file does not exist: " << tbt_file << std::endl;
    // Skip this iteration if the file does not exist
  }

  // Launch a thread to process this stream
  std::cout << "Launching thread for Stream ID: " << stream << std::endl;
  std::string shared_file =
      shared_file_dir + "/" + date + "_" + stream + ".csv";

  try {

    ProcessCompressedFromStart(tbt_file, output_dir, shared_file);
    std::cout << "Thread launched successfully for Stream ID: " << stream
              << std::endl;
  } catch (const std::bad_alloc &e) {
    std::cerr
        << "Memory allocation failed while launching thread for Stream ID: "
        << stream << std::endl;
    std::cerr << "Exception message: " << e.what() << std::endl;
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  std::cout << "All streams processed successfully!" << std::endl;
  return 0;
}
