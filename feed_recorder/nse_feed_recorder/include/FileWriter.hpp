#ifndef FILEWRITER_H
#define FILEWRITER_H

#include <cstdint>
#include <string>
#include <vector>

#include "StreamStats.hpp"

// Writes one stream's packets and its missing-sequence log.
//
// <date_folder>/data/<DT>_<stream>_data.bin
//     repeated records: [uint64 recv_timestamp][raw NSE packet (38 or 45 bytes, starts with StreamHeader)]
// <date_folder>/missinglog/<DT>_<stream>.csv
//     one "start,end\n" line per gap (inclusive), written immediately so the recovery process can tail it.
//
// Not thread-safe: owned and used by exactly one receiver thread.
class FileWriter {
  public:
    FileWriter(const std::string &date_folder_, uint16_t stream_id_, const std::string &derivative_,
               size_t buffer_bytes_, int64_t flush_interval_ns_, StreamStats &stats_);
    ~FileWriter();
    FileWriter(const FileWriter &)            = delete;
    FileWriter &operator=(const FileWriter &) = delete;

    // Returns false if the packet was a duplicate / late arrival and was not written.
    auto WriteMessage(uint32_t sequence_number_, uint64_t timestamp_, const char *data_, uint16_t length_) -> bool;

    // Called when the socket has been drained; flushes if enough time has passed since the last flush.
    void FlushIfDue(int64_t now_monotonic_ns_);
    void Flush();

    [[nodiscard]] auto ExpectedSequence() const -> uint32_t { return _m_expected_sequence_number; }
    [[nodiscard]] auto DataPath() const -> const std::string & { return _m_data_path; }

  private:
    void LogMissingSequence(uint32_t start_range_, uint32_t end_range_);
    void ResumeFromExistingFile();
    void Append(const void *data_, size_t length_);

    std::string _m_data_path;
    std::string _m_gap_path;
    std::string _m_derivative;
    uint16_t    _m_stream;
    int         _m_data_fd{-1};
    int         _m_gap_fd{-1};

    std::vector<char> _m_buffer;
    size_t            _m_used{0};
    uint64_t          _m_file_size{0};
    uint32_t          _m_first_seq_in_buffer{0};
    uint32_t          _m_last_seq_in_buffer{0};
    int64_t           _m_flush_interval_ns;
    int64_t           _m_last_flush_ns{0};

    uint32_t     _m_expected_sequence_number{1};
    StreamStats &_m_stats;
};

#endif  // FILEWRITER_H
