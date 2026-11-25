#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <thread>
#include "include/EpollHandler.hpp"
#include "include/FileWriter.hpp"
#include "include/NSE_FeedRecorderSettings.hpp"
#include "include/UDPReceiver.hpp"
#include "Logger.hpp"
using std::time;

using JsonT = nlohmann::json;

void RunOnCore( const NSE_Configurations &stream_settings_, const std::string &output_folder_) {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(stream_settings_._coreAffinity, &cpuset);
    std::cout << "work is set up for core :" << stream_settings_._coreAffinity<< std::endl;
    pthread_t thread = pthread_self();
    if (pthread_setaffinity_np(thread, sizeof(cpu_set_t), &cpuset) != 0) {
        std::cerr << "Error setting thread affinity for core " << stream_settings_._coreAffinity<< std::endl;
    }

    // std::string filePath = output_folder_ + "/" + stream_settings_._derivativeType + "_" +
    //                        std::to_string(stream_settings_._streamId) + "_data" + ".bin";
    // std::string csvPath  =  output_folder_ + "/missinglog/" + stream_settings_._derivativeType + "_" + std::to_string(stream_settings_._streamId) + ".csv";
    
    FileWriter  fileWriter(output_folder_,stream_settings_._streamId,stream_settings_._derivativeType);
    UDPReceiver udpSecondaryReceiver(stream_settings_._derivativeType, "239.255.255.255",
                                     stream_settings_._secondaryEthInterface, stream_settings_._secondaryPort,
                                     stream_settings_._streamId, fileWriter);
    UDPReceiver udpPrimaryReceiver(stream_settings_._derivativeType, stream_settings_._iPAddress,
                                   stream_settings_._secondaryEthInterface, stream_settings_._secondaryPort,
                                   stream_settings_._streamId, fileWriter);

    EpollHandler epollHandler(udpPrimaryReceiver, udpSecondaryReceiver);

    //   // Initialize the FileWriter after the initial sequence number is set
    std::thread epollThread(&EpollHandler::Run, &epollHandler);
    std::this_thread::sleep_for(std::chrono::seconds(1));  // Allow time for the initial packet to be received

    epollThread.join();
}

auto main(int argc, char* argv[]) -> int {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <Config.json>" << std::endl;
        return 1;
    }

    std::string configPath = argv[1];

    std::time_t tmptr = time(nullptr);
    std::tm     time  = *std::localtime(&tmptr);

    // Format the date as YYYYMMDD
    std::ostringstream dateStream;
    dateStream << std::put_time(&time, "%Y%m%d");
    std::string dateStr = dateStream.str();

    std::ifstream file(configPath);
    if (!file.is_open()) {
        std::cerr << "Could not open the config file: " << configPath << std::endl;
        return 1;
    }

    std::cout << "Using config file: " << configPath << std::endl;
    std::cout << "Today's date string: " << dateStr << std::endl;
    // Construct the base output folder
    JsonT config;
    file >> config;
    std::string baseFolder = config["base_path"];
    std::cout<<"Base Path : "<<baseFolder<<std::endl;
    if (!std::filesystem::exists(baseFolder)) {
        if (!std::filesystem::create_directories(baseFolder)) {
            std::cerr << "Failed to create output directory." << std::endl;
            return -1;
        }
    }
    std::string dateFolder = baseFolder + "/" + dateStr ;

    // Create the output folder structure if it doesn't exist
    if (!std::filesystem::exists(dateFolder)) {
        if (!std::filesystem::create_directories(dateFolder)) {
            std::cerr << "Failed to create output directory." << std::endl;
            return -1;
        }
    }

    std::vector<std::thread> threads;

    for (const auto &setting : config["NSE_Feed_Recorder_Settings"]) {
        NSE_Configurations streamSettings;
        std::cout << setting.dump() << std::endl;
        streamSettings._derivativeType        = setting["DerivativeType"];
        streamSettings._iPAddress             = setting["secondary_ip"];
        streamSettings._secondaryEthInterface = setting["interface"];
        streamSettings._secondaryPort         = setting["secondary_port"];
        streamSettings._streamId              = setting["stream_id"];
        streamSettings._coreAffinity          = setting["core_affinity"];

        // if(streamSettings._streamId==1 && streamSettings._derivativeType=="FO")
        {
            threads.emplace_back(RunOnCore, streamSettings, dateFolder);
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }

    for (auto &thread : threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    return 0;
}
