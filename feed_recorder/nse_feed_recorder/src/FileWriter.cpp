#include "../include/FileWriter.hpp"

#include <x86intrin.h>

#include <cstdint>
#include <ctime>
#include <fstream>
#include <iostream>
#include <mutex>
#include <nlohmann/json.hpp>
#include <filesystem>
namespace fs = std::filesystem;



FileWriter::FileWriter(const std::string & base_folder_,const uint16_t & stream_id,const std::string & derivative_type )
    : _m_stream(stream_id),_m_derivative(derivative_type),
      _m_expected_sequence_number(1) {
  try {
           
            std::string subfolder=base_folder_+"/data";
            fs::create_directories(subfolder);
            std::string missing_directory=base_folder_+"/missinglog";
            fs::create_directories(missing_directory);
            // Step 3: build final file path
            std::string filename=subfolder +"/"+ _m_derivative +"_" +std::to_string(_m_stream)+"_data.bin"; 
            std::string csv_file = missing_directory + "/" + _m_derivative + "_" + std::to_string(_m_stream) + ".csv";

            // Step 4: open file in append+binary mode
            _m_outfile.open(filename, std::ios::binary | std::ios::app);
             _m_csvfile.open(csv_file, std::ios::app);

            if (!_m_outfile.is_open()) {
                throw std::runtime_error("Failed to open file:" + filename);
            }

            if (!_m_csvfile.is_open()) {
                throw std::runtime_error("Unable to open file: " + csv_file);
            }
            static thread_local char customBuffer[1024];
            _m_outfile.rdbuf()->pubsetbuf(customBuffer, sizeof(customBuffer));

            
          }   
  
        catch (const std::exception& ex) {
            throw; // rethrow or handle as you prefer
        }
}

void FileWriter::LogMissingSequence(uint32_t start_range_, uint32_t end_range_) {
    _m_csvfile << start_range_ << "," << end_range_ << "\n";
    _m_csvfile.flush();  // ensure it’s written (optional, but good for logging)
}
uint64_t getNanoTimestampFrom1980_IST() {
    // Offset in nanoseconds from 1970 to 1980 (10 years)
    const uint64_t epoch_offset_ns = 315532800ULL * 1000000000ULL;

    // Offset for 5 hours and 30 minutes in nanoseconds
    const uint64_t ist_offset_ns = (5 * 60 * 60 + 30 * 60) * 1000000000ULL;

    // Get current time in nanoseconds since 1970
    auto now = std::chrono::system_clock::now().time_since_epoch();
    uint64_t now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();

    // Subtract the offset for 1980 and add the IST offset
    return now_ns - epoch_offset_ns + ist_offset_ns;
}

void FileWriter::WriteMessage(uint32_t sequence_number_, const char *data_,
                              uint32_t length_, uint16_t stream_id_,
                              std::string &derivative_) {
  std::lock_guard<std::mutex> lock(_writeMutex);

  if (sequence_number_ > _m_expected_sequence_number) {
    
    uint64_t tsc= getNanoTimestampFrom1980_IST();
    _m_outfile.write(reinterpret_cast<const char *>(&tsc), sizeof(tsc));
    _m_outfile.write(data_, length_);
    LogMissingSequence(_m_expected_sequence_number, sequence_number_ - 1);
    _m_expected_sequence_number = sequence_number_ + 1;
  } else if (sequence_number_ == _m_expected_sequence_number) {
    // uint64_t tsc = __rdtsc();
    uint64_t tsc= getNanoTimestampFrom1980_IST();
    _m_outfile.write(reinterpret_cast<const char *>(&tsc), sizeof(tsc));
    _m_outfile.write(data_, length_);
    ++_m_expected_sequence_number;
  }
  _m_outfile.flush(); // Ensure no pending data is left
}

FileWriter::~FileWriter() {
    if (_m_csvfile.is_open()) {
        _m_csvfile.close();
    }
    if(_m_outfile.is_open()){
      _m_outfile.close();
    }
}