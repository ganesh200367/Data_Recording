#ifndef FILEWRITER_H
#define FILEWRITER_H

#include <cstdint>
#include <fstream>
#include <boost/thread/mutex.hpp>
#define BUFFER_SIZE 1024

class FileWriter {
public:
  explicit FileWriter(const std::string &filename_,const uint16_t & streamid_, const std::string & derivative_);
   ~FileWriter();  
  void LogMissingSequence(uint32_t start_range_, uint32_t end_range_);
  void WriteMessage(uint32_t sequence_number_, const char *data_,
                    uint32_t length_, uint16_t stream_id_,
                    std::string &derivative_);

  
private:
  std::mutex _writeMutex;
  std::ofstream _m_outfile;
  std::ofstream _m_csvfile;
  std::string _m_derivative;
  uint16_t    _m_stream;
  uint32_t _m_expected_sequence_number;

};

#endif // FILEWRITER_H
 