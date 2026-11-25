#include "TbtDataProcessor.hpp"
#include <nlohmann/json.hpp>
using JsonT = nlohmann::json;

void launchDerivative(const std::string &derivativeType, const JsonT &settings, 
                      const std::string &basePath, std::vector<std::thread> &threads) {
    int streamStart = settings["stream_start"];
    int streamEnd   = settings["stream_end"];
    int coreStart   = settings["core_start"];

    std::cout << "[INFO] Launching " << derivativeType 
              << " derivatives from stream " << streamStart 
              << " to " << streamEnd 
              << " starting at core " << coreStart << std::endl;

    for (int stream = streamStart; stream <= streamEnd; ++stream) {
        int core = coreStart + (stream - streamStart);

        std::cout << "[INFO] Creating thread for " << derivativeType 
                  << " | Stream: " << stream 
                  << " | Core: " << core << std::endl;

        threads.emplace_back([core, derivativeType, stream, basePath]() {
            std::cout << "[INFO] Thread started for " << derivativeType 
                      << " | Stream: " << stream 
                      << " | Core: " << core << std::endl;

            TbtDataProcessor processor(core, derivativeType, stream, basePath);
            processor.ProcessCoreData();

            std::cout << "[INFO] Thread finished for " << derivativeType 
                      << " | Stream: " << stream 
                      << " | Core: " << core << std::endl;
        });

        std::this_thread::sleep_for(std::chrono::milliseconds(200)); // slight delay between thread spawns
    }

    std::cout << "[INFO] Finished launching all " << derivativeType 
              << " derivatives." << std::endl;
}
auto main(int argc, char *argv[]) -> int {
    if (argc < 2) {
        std::cerr << "[ERROR] Usage: " << argv[0] << " <config.json>" << std::endl;
        return 1;
    }

    std::string configPath = argv[1];
    std::cout << "[INFO] Starting application with config file: " << configPath << std::endl;

    std::ifstream file(configPath);
    if (!file.is_open()) {
        std::cerr << "[ERROR] Could not open the config file: " << configPath << std::endl;
        return 1;
    }

    JsonT config;
    try {
        config = nlohmann::json::parse(file);
        std::cout << "[INFO] Config file parsed successfully." << std::endl;
    } catch (const std::exception &ex) {
        std::cerr << "[ERROR] Failed to parse config file [" << configPath 
                  << "]. Error: " << ex.what() << std::endl;
        return 1;
    }

    std::string tbt_base_path   = config.value("TBT_Base_Path", "");
    std::string derivativeType  = config.value("derivative_type", "");

    if (tbt_base_path.empty()) {
        std::cerr << "[ERROR] TBT_Base_Path is missing or empty in config!" << std::endl;
        return 1;
    }

    std::cout << "[INFO] TBT_Base_Path: " << tbt_base_path << std::endl;
    std::cout << "[INFO] Derivative type: " << derivativeType << std::endl;

    std::string basePath = tbt_base_path;
    std::vector<std::thread> threads;

    if (derivativeType == "FO" && config.contains("fo_derivative")) {
        std::cout << "[INFO] Launching FO derivative..." << std::endl;
        launchDerivative("FO", config["fo_derivative"], basePath, threads);
    } 
    else if (derivativeType == "CM" && config.contains("cm_derivative")) {
        std::cout << "[INFO] Launching CM derivative..." << std::endl;
        launchDerivative("CM", config["cm_derivative"], basePath, threads);
    } 
    else if (derivativeType == "CD" && config.contains("cd_derivative")) {
        std::cout << "[INFO] Launching CD derivative..." << std::endl;
        launchDerivative("CD", config["cd_derivative"], basePath, threads);
    }
    else if (derivativeType == "CMCD") {
        std::cout << "[INFO] Launching CMCD derivatives..." << std::endl;
        if (config.contains("cm_derivative")) {
            std::cout << "[INFO] Launching CM derivative..." << std::endl;
            launchDerivative("CM", config["cm_derivative"], basePath, threads);
        }
        if (config.contains("cd_derivative")) {
            std::cout << "[INFO] Launching CD derivative..." << std::endl;
            launchDerivative("CD", config["cd_derivative"], basePath, threads);
        }
    } 
    else if (derivativeType == "ALL") {
        std::cout << "[INFO] Launching ALL derivatives..." << std::endl;
        if (config.contains("fo_derivative")) {
            std::cout << "[INFO] Launching FO derivative..." << std::endl;
            launchDerivative("FO", config["fo_derivative"], basePath, threads);
        }
        if (config.contains("cm_derivative")) {
            std::cout << "[INFO] Launching CM derivative..." << std::endl;
            launchDerivative("CM", config["cm_derivative"], basePath, threads);
        }
        if (config.contains("cd_derivative")) {
            std::cout << "[INFO] Launching CD derivative..." << std::endl;
            launchDerivative("CD", config["cd_derivative"], basePath, threads);
        }
    }
    else {
        std::cerr << "[ERROR] Invalid or missing derivative_type in config: " 
                  << derivativeType << std::endl;
        return 1;
    }

    std::cout << "[INFO] Waiting for all threads to complete..." << std::endl;
    for (auto &thread : threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }

    std::cout << "[INFO] All threads completed. Exiting application successfully." << std::endl;
    return 0;
}