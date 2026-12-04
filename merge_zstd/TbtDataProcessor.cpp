#include "TbtDataProcessor.hpp"

#include <utility>

TbtDataProcessor::TbtDataProcessor(int core_, std::string derivativetype_, uint16_t stream_, const std::string &basePath_,
                                   const OutputOptions &outputOptions_)
    : _core(core_), _basePath(basePath_), _derivativetype(std::move(derivativetype_)), _stream(stream_),
      _outputOptions(outputOptions_)
{
  
    // _primaryPath = basePath_ + "/data/" + _derivativetype+ "_" + std::to_string(_stream) + "_data.bin";
    // _recoveryPath = basePath_ +  + "/recovery/" + _derivativetype + "_streamId_recovery_" + std::to_string(_stream) + ".bin";
    // _outputPath = basePath_  + "/merge/" + _derivativetype + "_merge_" + std::to_string(_stream) + ".bin";
     std::string dateStr = GetCurrentDate();
    // std::string dateStr ="20250918";
    _primaryPath = basePath_ + "/" + dateStr + "/data/" + _derivativetype+ "_" + std::to_string(_stream) + "_data.bin";
    _recoveryPath = basePath_ + "/" + dateStr + "/recovery/" + _derivativetype + "_recovery_" + std::to_string(_stream) + ".bin";
    _outputPath = basePath_ + "/" + dateStr + "/merge/" + _derivativetype + "_merge_" + std::to_string(_stream) + ".bin";
}

auto TbtDataProcessor::GetCurrentDate() -> std::string
{
    std::time_t tptr = std::time(nullptr);
    std::tm time = *std::localtime(&tptr);
    std::ostringstream dateStream;
    dateStream << std::put_time(&time, "%Y%m%d");
    return dateStream.str();
}

auto TbtDataProcessor::CreateOutputDirectories() -> bool {

        std::string dateFolder = _basePath+ "/" + GetCurrentDate();
        // std::string dateFolder = _basePath + "/20250918";

        std::string mergeFolder = dateFolder + "/merge";

        if (std::filesystem::exists(mergeFolder)) {
            return true;
        }

        if (!std::filesystem::create_directories(mergeFolder)) {
            throw std::runtime_error("Failed to create directories: " + mergeFolder);
        }

        return true; // Directories created successfully
 
}
void TbtDataProcessor::SetupCpuAffinity()
{
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(_core, &cpuset);

    pthread_t thread = pthread_self();
    if (pthread_setaffinity_np(thread, sizeof(cpu_set_t), &cpuset) != 0)
    {
        std::cerr << "Error setting thread affinity for core " << _core << std::endl;
    }
}

auto TbtDataProcessor::GetSequenceNumber(const char *entry_) -> uint32_t
{
    return *(uint32_t *)(entry_ + 12);
}

void TbtDataProcessor::ReadAndWriteMessage(InputFile &inputFile_, OutputFile &outputFile_, const char *entry_)
{
    uint16_t messageType = *(uint16_t *)(entry_ + 8);
    int messageSize = (messageType == 38) ? 46 : 53;
    char message[messageSize];
    if (inputFile_.read(message, messageSize - EntrySize))
    {
        outputFile_.write(message, messageSize - EntrySize);
    }
    else
    {
        std::cerr << "Error reading message of size " << messageSize << std::endl;
    }
}

void TbtDataProcessor::ReadAndWriteMessageRecovery(InputFile &inputFile_, OutputFile &outputFile_, const char *entry_)
{
    uint16_t messageType = *(uint16_t *)(entry_);
    int messageSize = (messageType == 38) ? 38 : 45;
    char message[messageSize];
    if (inputFile_.read(message, messageSize - EntrySizeRecovery))
    {
        outputFile_.write(message, messageSize - EntrySizeRecovery);
    }
    else
    {
        std::cerr << "[Error] reading message of size " << messageSize << std::endl;
    }
}
// uint32_t TbtDataProcessor::readFirstSequence(std::ifstream &file)
// {
//     file.seekg(12, std::ios::beg);
//     uint32_t sequence = 0;
//     file.read(reinterpret_cast<char *>(&sequence), sizeof(sequence));
//     file.seekg(0, std::ios::beg);
//     return sequence;
// }


auto TbtDataProcessor::ReadMessages(InputFile &currentFile_, InputFile &recoveryFile_, OutputFile &outputFile_, uint32_t &expectedSequence_, std::streampos &filePosition_) -> bool
{
    char entry[EntrySize];

    if (currentFile_.read(entry, EntrySize))
    {
        uint32_t sequence = GetSequenceNumber(entry);

        if (expectedSequence_ == -1)
        {
            expectedSequence_ = sequence;
        }

        // std::cout << "message length : " << *((uint16_t *)&entry[8]) << "  sequence no  : " << sequence << std::endl;
        // sleep(1);

        if (sequence == expectedSequence_)
        {
            outputFile_.write(entry, EntrySize);
            ReadAndWriteMessage(currentFile_, outputFile_, entry);

            expectedSequence_++;
            filePosition_ = currentFile_.tellg();
            return true; // Successfully read a message
        }
        if (sequence > expectedSequence_)
        {
            // std::cout << "Missing sequence: " << expectedSequence << ", switching to recovery file." << std::endl;
            // sleep(1);
            filePosition_ = currentFile_.tellg();                                        // Save the current position
            currentFile_.seekg(filePosition_ - static_cast<std::streamoff>(EntrySize)); // Update position
            filePosition_ = currentFile_.tellg();                                        // to save the position
            // Update the file position after rewind

            return false; // Signal to switch to recovery
        }
        
        // std::cout << "[ERROR] : sequence less than expected sequence " << std::endl;
       
    }
    else if (recoveryFile_.eof() && currentFile_.eof())
    {
        std::cout << "end of both file" << std::endl;
        return false;
    }
    else if (currentFile_.eof())
    {
        // std::cout << "[INFO]Expected Sequence after the end of recovery file : " << expectedSequence_ << " : derivativeType and stream :" << _derivativetype << "-" << _stream << std::endl;
        return false;
    }

    return true; // If no sequence issues, return true
}

auto TbtDataProcessor::SwitchToRecovery(InputFile &recoveryFile_, InputFile &primaryFile_, OutputFile &outputFile_, uint32_t &expectedSequence_, std::streampos &recoveryPosition_, std::streampos &lastPrimaryPosition_) -> bool
{
    recoveryFile_.clear();
    recoveryFile_.seekg(recoveryPosition_); // Seek to the last read position in recovery

    char entry[EntrySizeRecovery];
    bool foundInRecovery = false;
    
    while (true)
    {    
        if (recoveryFile_.read(entry, EntrySizeRecovery))
        {
            uint32_t recoverySequence = *(uint32_t *)(entry + 4);
            // std::cout << "Expected sequence: " << expectedSequence << std::endl;
            // std::cout << "Recovered sequence: " << recoverySequence << std::endl;

            if (recoverySequence == expectedSequence_)
            {  

                uint64_t tsc = *(uint64_t *)(entry + 9);
                // std::cout<<tsc<<std::endl;

                // uint64_t tsc = 0;

                outputFile_.write(reinterpret_cast<const char *>(&tsc), sizeof(tsc));
                outputFile_.write(entry, EntrySizeRecovery);
                ReadAndWriteMessageRecovery(recoveryFile_, outputFile_, entry);

                ++expectedSequence_;

                recoveryPosition_ = recoveryFile_.tellg(); // Update recovery position
                foundInRecovery = true;
            }
            else if (recoverySequence > expectedSequence_)
            {
                // We can't find the expected sequence in recovery, go back to primary
                // std::cout << "Recovery sequence greater than expected. Switching back to primary file,Expected Sequence : " << expectedSequence << std::endl;

                recoveryPosition_ = recoveryFile_.tellg();                                        // Save the current position
                recoveryFile_.seekg(recoveryPosition_ - static_cast<std::streamoff>(EntrySizeRecovery)); // Move back by ENTRY_SIZE
                recoveryPosition_ = recoveryFile_.tellg();                                        // Update the file position after rewind
                break;
                // Switch back to primary file
            }
            else
            
            {   
             
                // std::cout << "[WARNING]recovery sequence smaller than the expected sequence :" << recoverySequence<<"-"<<expectedSequence_<<std::endl;
                //  std::cout <<  "[WARNING] DerivativeType and Stream :" << _derivativetype << "-" << _stream << std::endl;
            }
        }
        else if (primaryFile_.eof() && recoveryFile_.eof())
        {
            std::cout << "[INFO]End of Both File," << " DerivativeType and Stream :" << _derivativetype<< "-" << _stream << std::endl;
            return false;
        }
        else if (recoveryFile_.eof() && !primaryFile_.eof())
        {
            // std::cout << "[INFO]Reached the end of the recovery file but not primary file." << std::endl;
            // std::cout << "[INFO]Last Sequence from Primary(2) : " << expectedSequence_ - 1 << std::endl;
            break;
        }
    }

    if (!foundInRecovery) // only when not able to find the sequence which is expected to be in recovered sequence at that position.//search for expected sequence +1;
    {
        // std::cout << "[MISSING]Missing sequence " << expectedSequence_ << " not found in recovery file. Incrementing expected sequence." << _derivativetype<< "-" <<_stream<< std::endl; // it will first jump into
        expectedSequence_++;
        // Increment expected sequence if not found in recovery
        primaryFile_.clear();
        primaryFile_.seekg(lastPrimaryPosition_);
    }
    // every time there is missing it will switch
    return true; // goes to the primary sequence
}

void TbtDataProcessor::CopyPrimaryFile(InputFile &primaryFile_, OutputFile &outputFile_)
{
    // Primary records are already in merge format: copy every record unchanged.
    char entry[EntrySize];
    while (primaryFile_.read(entry, EntrySize))
    {
        outputFile_.write(entry, EntrySize);
        ReadAndWriteMessage(primaryFile_, outputFile_, entry);
    }
}

void TbtDataProcessor::CopyRecoveryFile(InputFile &recoveryFile_, OutputFile &outputFile_)
{
    // Recovery records are written the same way SwitchToRecovery writes them (tsc + entry + message),
    // so the output keeps the merge format.
    char entry[EntrySizeRecovery];
    while (recoveryFile_.read(entry, EntrySizeRecovery))
    {
        uint64_t tsc = *(uint64_t *)(entry + 9);
        outputFile_.write(reinterpret_cast<const char *>(&tsc), sizeof(tsc));
        outputFile_.write(entry, EntrySizeRecovery);
        ReadAndWriteMessageRecovery(recoveryFile_, outputFile_, entry);
    }
}

void TbtDataProcessor::ProcessCoreData()
{
    SetupCpuAffinity();

    if (!CreateOutputDirectories())
    {
        std::cerr << "Failed to create output directory." << std::endl;
        return;
    }
   
    // Inputs may be plain .bin or zstd .bin.zst (detected per file); output format comes from the config.
    InputFile primaryFile;
    InputFile recoveryFile;
    OutputFile outputFile;
    std::string inputPath;
    std::string error;
    FileFormat inputFormat{};
    if (ResolveInput(_primaryPath, inputPath, inputFormat, error) && primaryFile.open(inputPath, inputFormat)) {
        std::cout << "[INFO] primary  (" << ToString(inputFormat) << ") " << inputPath << std::endl;
    } else if (!error.empty()) {
        std::cerr << "[ERROR] " << error << std::endl;
    }
    error.clear();
    if (ResolveInput(_recoveryPath, inputPath, inputFormat, error) && recoveryFile.open(inputPath, inputFormat)) {
        std::cout << "[INFO] recovery (" << ToString(inputFormat) << ") " << inputPath << std::endl;
    } else if (!error.empty()) {
        std::cerr << "[ERROR] " << error << std::endl;
    }
    outputFile.open(_outputPath, _outputOptions);

    if (!primaryFile.is_open() && !recoveryFile.is_open())
    {
        std::cerr << "Error: Could not open primary file " << _primaryPath << " or recovery file " << _recoveryPath << std::endl;
        return;
    }
    if (!outputFile.is_open())
    {
        std::cerr << "Error: Could not open output file." << std::endl;
        return;
    }

    // Only one of the two inputs exists: copy it to the merge output as-is, nothing to merge.
    if (!primaryFile.is_open() || !recoveryFile.is_open())
    {
        bool fromRecovery = !primaryFile.is_open();
        std::cout << "[WARNING] " << (fromRecovery ? "primary" : "recovery") << " file missing ("
                  << (fromRecovery ? _primaryPath : _recoveryPath) << "), copying "
                  << (fromRecovery ? "recovery" : "primary") << " file to output, " << _derivativetype << "-" << _stream << std::endl;
        if (fromRecovery) {
            CopyRecoveryFile(recoveryFile, outputFile);
        } else {
            CopyPrimaryFile(primaryFile, outputFile);
        }
        primaryFile.close();
        recoveryFile.close();
        if (outputFile.close()) {
            std::cout << "[INFO] output (" << ToString(_outputOptions.format) << ") " << outputFile.Path() << std::endl;
        }
        std::cout << "[INFO]work finished for core, " << _core << "derivativeType and stream :" << _derivativetype << "-" << _stream << std::endl;
        return;
    }

    uint32_t expectedSequence = 1;
    std::streampos primaryFilePosition = primaryFile.tellg();
    std::streampos recoveryFilePosition = recoveryFile.tellg();


    while (true)
    {
        // Try reading from the primary file
        if (!ReadMessages(primaryFile, recoveryFile, outputFile, expectedSequence, primaryFilePosition))
        {
            
            std::streampos lastPrimaryPosition = primaryFilePosition;
            //  sleep(3);
            if (!SwitchToRecovery(recoveryFile, primaryFile, outputFile, expectedSequence, recoveryFilePosition, lastPrimaryPosition))
            {
                break;
            }
            if (primaryFile.eof() && recoveryFile.eof())
            {
                std::cout << "[INFO]Both file closed : " << std::endl;
                break;
            }
        }

        if (primaryFile.eof() && recoveryFile.eof())
        {
            std::cout << "[INFO]Both file closed : " << std::endl;
            break;
        }
    }
    if (primaryFile.Restarts() + recoveryFile.Restarts() > 0) {
        std::cout << "[INFO] zstd input re-read from the start " << primaryFile.Restarts() + recoveryFile.Restarts()
                  << " time(s) for a long seek back, " << _derivativetype << "-" << _stream << std::endl;
    }
    primaryFile.close();
    recoveryFile.close();
    if (outputFile.close()) {
        std::cout << "[INFO] output (" << ToString(_outputOptions.format) << ") " << outputFile.Path() << std::endl;
    }
    std::cout << "[INFO]work finished for core, " << _core << "derivativeType and stream :" << _derivativetype << "-" << _stream << std::endl;
}
