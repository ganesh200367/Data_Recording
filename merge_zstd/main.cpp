#include "TbtDataProcessor.hpp"
#include <nlohmann/json.hpp>
#include <optional>
using JsonT = nlohmann::json;

void launchDerivative(const std::string &derivativeType, const JsonT &settings, 
                      const std::string &basePath, std::vector<std::thread> &threads,
                      const OutputOptions &outputOptions) {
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

        threads.emplace_back([core, derivativeType, stream, basePath, outputOptions]() {
            std::cout << "[INFO] Thread started for " << derivativeType 
                      << " | Stream: " << stream 
                      << " | Core: " << core << std::endl;

            TbtDataProcessor processor(core, derivativeType, stream, basePath, outputOptions);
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
void printUsage(const char *program) {
    std::cerr << "Usage: " << program << " <config.json> [--compress | --no-compress] [--compress-level N]\n"
              << "  inputs  : <stream>_data.bin or .bin.zst, and the recovery .bin or .bin.zst (detected per file)\n"
              << "  --compress           write the merge output as .bin.zst (zstd) instead of .bin\n"
              << "  --no-compress        write plain .bin even if the config enables compression\n"
              << "  --compress-level N   zstd level 1 (fastest) .. 19 (smallest), default 3\n"
              << "Flags override the \"compression\" / \"compression_level\" config keys." << std::endl;
}

auto main(int argc, char *argv[]) -> int {
    std::string               configPath;
    std::optional<FileFormat> cliFormat;
    std::optional<int>        cliLevel;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--compress") {
            cliFormat = FileFormat::Zstd;
        } else if (arg == "--no-compress") {
            cliFormat = FileFormat::Raw;
        } else if (arg == "--compress-level" && i + 1 < argc) {
            try {
                cliLevel = std::stoi(argv[++i]);
            } catch (const std::exception &) {
                std::cerr << "[ERROR] --compress-level needs a number, got '" << argv[i] << "'" << std::endl;
                return 1;
            }
        } else if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else if (!arg.empty() && arg[0] != '-' && configPath.empty()) {
            configPath = arg;
        } else {
            std::cerr << "[ERROR] Unknown argument '" << arg << "'" << std::endl;
            printUsage(argv[0]);
            return 1;
        }
    }
    if (configPath.empty()) {
        printUsage(argv[0]);
        return 1;
    }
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

    OutputOptions outputOptions;
    try {
        outputOptions.format = cliFormat.value_or(ParseFileFormat(config.value("compression", std::string("none"))));
        outputOptions.level  = cliLevel.value_or(config.value("compression_level", 3));
        if (outputOptions.level < 1 || outputOptions.level > 19) {
            throw std::invalid_argument("compression_level must be 1..19, got " + std::to_string(outputOptions.level));
        }
    } catch (const std::exception &ex) {
        std::cerr << "[ERROR] " << ex.what() << std::endl;
        return 1;
    }
    std::cout << "[INFO] Output format: " << ToString(outputOptions.format);
    if (outputOptions.format == FileFormat::Zstd) std::cout << " level " << outputOptions.level;
    std::cout << std::endl;

    std::string basePath = tbt_base_path;
    std::vector<std::thread> threads;

    if (derivativeType == "FO" && config.contains("fo_derivative")) {
        std::cout << "[INFO] Launching FO derivative..." << std::endl;
        launchDerivative("FO", config["fo_derivative"], basePath, threads, outputOptions);
    } 
    else if (derivativeType == "CM" && config.contains("cm_derivative")) {
        std::cout << "[INFO] Launching CM derivative..." << std::endl;
        launchDerivative("CM", config["cm_derivative"], basePath, threads, outputOptions);
    } 
    else if (derivativeType == "CD" && config.contains("cd_derivative")) {
        std::cout << "[INFO] Launching CD derivative..." << std::endl;
        launchDerivative("CD", config["cd_derivative"], basePath, threads, outputOptions);
    }
    else if (derivativeType == "CMCD") {
        std::cout << "[INFO] Launching CMCD derivatives..." << std::endl;
        if (config.contains("cm_derivative")) {
            std::cout << "[INFO] Launching CM derivative..." << std::endl;
            launchDerivative("CM", config["cm_derivative"], basePath, threads, outputOptions);
        }
        if (config.contains("cd_derivative")) {
            std::cout << "[INFO] Launching CD derivative..." << std::endl;
            launchDerivative("CD", config["cd_derivative"], basePath, threads, outputOptions);
        }
    } 
    else if (derivativeType == "ALL") {
        std::cout << "[INFO] Launching ALL derivatives..." << std::endl;
        if (config.contains("fo_derivative")) {
            std::cout << "[INFO] Launching FO derivative..." << std::endl;
            launchDerivative("FO", config["fo_derivative"], basePath, threads, outputOptions);
        }
        if (config.contains("cm_derivative")) {
            std::cout << "[INFO] Launching CM derivative..." << std::endl;
            launchDerivative("CM", config["cm_derivative"], basePath, threads, outputOptions);
        }
        if (config.contains("cd_derivative")) {
            std::cout << "[INFO] Launching CD derivative..." << std::endl;
            launchDerivative("CD", config["cd_derivative"], basePath, threads, outputOptions);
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