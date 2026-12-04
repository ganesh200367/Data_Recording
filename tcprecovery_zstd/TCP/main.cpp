#include "include/Logger.hpp"
#include "include/TCPRecovery.hpp"
#include <ctime>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <optional>
#include <pthread.h> // for CPU affinity
#include <unistd.h>
#include <vector>

using JsonT = nlohmann::json;

void Runprocess(const std::string & type, const std::string & ip, const uint16_t & port ,const uint16_t & stream_id, 
               const std::string &output_folder_, const std::string & recovery_path_,
               const OutputOptions &output_options_, const RecoveryOptions &recovery_options_) {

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
                          inputPath, outputPath, csvPath, output_options_, recovery_options_);

  tcpRecovery.Run();

  LOG(INFO,
      "recovery of data from , Derivative Type : {}, StreamId : {}",
       type,stream_id);
}

void PrintUsage(const char *program_) {
    std::cerr << "Usage: " << program_ << " <config_file.json> [--compress | --no-compress] [--compress-level N]\n"
              << "  --compress           write <type>_recovery_<stream>.bin.zst (zstd) instead of .bin\n"
              << "  --no-compress        write plain .bin even if the config enables compression\n"
              << "  --compress-level N   zstd level 1 (fastest) .. 19 (smallest), default 3\n"
              << "Flags override the \"compression\" / \"compression_level\" config keys.\n";
}

auto main(int argc, char* argv[]) -> int {
    std::string                 config_file;
    std::optional<OutputFormat> cliFormat;
    std::optional<int>          cliLevel;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--compress") {
            cliFormat = OutputFormat::Zstd;
        } else if (arg == "--no-compress") {
            cliFormat = OutputFormat::Raw;
        } else if (arg == "--compress-level" && i + 1 < argc) {
            try {
                cliLevel = std::stoi(argv[++i]);
            } catch (const std::exception &) {
                std::cerr << "--compress-level needs a number, got '" << argv[i] << "'\n";
                return 1;
            }
        } else if (arg == "-h" || arg == "--help") {
            PrintUsage(argv[0]);
            return 0;
        } else if (!arg.empty() && arg[0] != '-' && config_file.empty()) {
            config_file = arg;
        } else {
            std::cerr << "Unknown argument '" << arg << "'\n";
            PrintUsage(argv[0]);
            return 1;
        }
    }
    if (config_file.empty()) {
        PrintUsage(argv[0]);
        return 1;
    }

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

    OutputOptions outputOptions;
    try {
        outputOptions.format = cliFormat.value_or(ParseOutputFormat(config.value("compression", std::string("none"))));
        outputOptions.level  = cliLevel.value_or(config.value("compression_level", 3));
        if (outputOptions.level < 1 || outputOptions.level > 19) {
            throw std::invalid_argument("compression_level must be 1..19, got " + std::to_string(outputOptions.level));
        }
    } catch (const std::exception &ex) {
        std::cerr << "[ERROR] " << ex.what() << "\n";
        return 1;
    }
    RecoveryOptions recoveryOptions;
    recoveryOptions.request_gap_ms   = config.value("request_gap_ms", recoveryOptions.request_gap_ms);
    recoveryOptions.recv_timeout_sec = config.value("recv_timeout_sec", recoveryOptions.recv_timeout_sec);
    if (recoveryOptions.request_gap_ms < 0 || recoveryOptions.recv_timeout_sec < 1) {
        std::cerr << "[ERROR] request_gap_ms must be >= 0 and recv_timeout_sec >= 1\n";
        return 1;
    }
    try {
        recoveryOptions.range_mode = ParseRangeMode(config.value("range_mode", std::string("all")));
    } catch (const std::exception &ex) {
        std::cerr << "[ERROR] " << ex.what() << "\n";
        return 1;
    }
    // "skip_first" continues the file a "first_only" run wrote during market hours: one recovery file per stream.
    outputOptions.append = recoveryOptions.range_mode == RangeMode::SkipFirst;
    std::cout << "[INFO] range mode " << ToString(recoveryOptions.range_mode)
              << (outputOptions.append ? " (appending to existing recovery files)" : "") << std::endl;

    std::cout << "[INFO] output format " << ToString(outputOptions.format);
    if (outputOptions.format == OutputFormat::Zstd) std::cout << " level " << outputOptions.level;
    std::cout << std::endl;
    std::cout << "[INFO] request gap " << recoveryOptions.request_gap_ms << " ms, receive timeout "
              << recoveryOptions.recv_timeout_sec << " s" << std::endl;

    InstallStopHandlers();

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
        for (int sid = start; sid <= end && !StopRequested(); ++sid) {
            std::string type = cfg["type"];
            std::string ip   = cfg["ip"];
            int port         = cfg["port"];
            int stream_id    = sid;

            Runprocess(type, ip, port, stream_id, dateFolder,recovery_date_folder, outputOptions, recoveryOptions);
        }
    }

    if (StopRequested()) {
        std::cout << "[INFO] Stopped by signal, output files closed cleanly" << std::endl;
        return 130;
    }
    return 0;
}