#include "include/Logger.hpp"
#include "include/TCPRecovery.hpp"
#include <ctime>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <pthread.h> // for CPU affinity
#include <unistd.h>
#include <vector>

using JsonT = nlohmann::json;

void Runprocess(const std::string & type, const std::string & ip, const uint16_t & port ,const uint16_t & stream_id, 
               const std::string &output_folder_, const std::string & recovery_path_) {

  std::string inputPath = output_folder_ + "/data/" + type+"_"+
                          std::to_string(stream_id) +
                          "_data.bin";
//   std::string recovery_path = recovery_path_;                        
  // std::ifstream tbt_file(input_path, std::ios::binary);

  std::string csvPath = output_folder_ + "/missinglog/" +
                        type + "_" +
                        std::to_string(stream_id) + ".csv";
  if (!std::filesystem::exists(output_folder_ + "/missinglog/")) {
    LOG(ERROR, "[WARNING] Directory does not exits : {}/missinglog", output_folder_);
    return;
  }

  LOG(INFO, "Directory exists :{}/missinglog", recovery_path_);
  if (!std::filesystem::exists(recovery_path_ + "/recovery/")) {
    if (!std::filesystem::create_directories(recovery_path_ + "/recovery/")) {
      LOG(ERROR, "[WARNING] Failed to create output directory: {}/recovery/",
          output_folder_);

      return;
    }
  }

  std::string outputPath = recovery_path_ + "/recovery/" +
                           type + "_recovery_" +
                           std::to_string(stream_id) + ".bin";


  TCPRecovery tcpRecovery(ip,port,stream_id ,
                          inputPath, outputPath, csvPath);

  tcpRecovery.Run();

  LOG(INFO,
      "recovery of data from , Derivative Type : {}, StreamId : {}",
       type,stream_id);
}

auto main(int argc, char* argv[]) -> int {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <config_file.json>\n";
        return 1;
    }

    std::string config_file = argv[1];

    // Get current date in YYYYMMDD format
    std::time_t now = std::time(nullptr);
    std::tm tmptr = *std::localtime(&now);
    std::ostringstream dateStream;
    dateStream << std::put_time(&tmptr, "%Y%m%d");
    std::string dateStr = dateStream.str();

    // Open and parse JSON config
    std::ifstream file(config_file);
    if (!file.is_open()) {
        std::cerr << "Could not open the recovery configuration file: "
                  << config_file << "\n";
        return 1;
    }

    JsonT config;
    file >> config;

    
    std::string baseFolder = config["base_path"];
    std::string recoveryFolder = config["recovery_path"];

    std::string recovery_date_folder = recoveryFolder+"/" + dateStr;
    // std::string recovery_date_folder =
    // if (!std::filesystem::exists(recovery_date_folder)) {
    //     if (!std::filesystem::create_directories(baseFolder)) {
    //         std::cerr << "Failed to create output directory: "
    //                   << baseFolder << "\n";
    //         return -1;
    //     }
    // }

    // Ensure date folder exists
    std::string dateFolder = baseFolder + "/" + dateStr;
    std::cout<< "[INFO] recovery_folder "<<recovery_date_folder<<std::endl;

    if (!std::filesystem::exists(recovery_date_folder)) {
        if (!std::filesystem::create_directories(recovery_date_folder)) {
            std::cerr << "Failed to create date directory: "
                      << recovery_date_folder << "\n";
            return -1;
        }
    }
    
  
    for (const auto& cfg : config["TCP_Recovery"]) {
        int start = cfg["start_stream"];
        int end   = cfg["end_stream"];
        for (int sid = start; sid <= end; ++sid) {
            std::string type = cfg["type"];
            std::string ip   = cfg["ip"];
            int port         = cfg["port"];
            int stream_id    = sid;

            Runprocess(type, ip, port, stream_id, dateFolder,recovery_date_folder);
        }
    }

    return 0;
}