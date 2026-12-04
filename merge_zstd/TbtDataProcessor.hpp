#ifndef TBT_DATA_PROCESSOR_HPP
#define TBT_DATA_PROCESSOR_HPP

#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>
#include <string>
#include <thread>
#include <ctime>
#include <sstream>
#include <filesystem>
#include <pthread.h>
#include <unistd.h>

#include "ZstdFile.hpp"

class TbtDataProcessor {
public:
    TbtDataProcessor(int core_,std::string derivativetype_,uint16_t stream_, const std::string &basePath_,
                     const OutputOptions &outputOptions_);
    void ProcessCoreData();

private:
    static constexpr int EntrySize = 16; 
    static constexpr int MaxMessageSize = 53;
    static constexpr int EntrySizeRecovery = 17; 


    int _core;
    std::string _basePath;
    std::string _primaryPath;
    std::string _recoveryPath;
    std::string _outputPath;
    std::string _derivativetype;
    uint16_t _stream;
    OutputOptions _outputOptions;

    auto GetSequenceNumber(const char *entry_) -> uint32_t;
    void ReadAndWriteMessage(InputFile &inputFile_, OutputFile &outputFile_, const char *entry_);
    void ReadAndWriteMessageRecovery(InputFile &inputFile_, OutputFile &outputFile_, const char *entry_);
    auto ReadMessages(InputFile &file_,InputFile &recoveryFile_, OutputFile &outputFile_, uint32_t &expectedSequence_, std::streampos &filePosition_) -> bool;
    auto SwitchToRecovery(InputFile &recoveryFile_, InputFile &primaryFile_, OutputFile &outputFile_, uint32_t &expectedSequence_, std::streampos &recoveryPosition_, std::streampos &lastPrimaryPosition_) -> bool;
    void CopyPrimaryFile(InputFile &primaryFile_, OutputFile &outputFile_);
    void CopyRecoveryFile(InputFile &recoveryFile_, OutputFile &outputFile_);
    void SetupCpuAffinity();
    auto GetCurrentDate() -> std::string;
    auto CreateOutputDirectories() -> bool;
};

#endif // TBT_DATA_PROCESSOR_HPP
