#include "FileWriter.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>

#include "Timestamping.hpp"
#include "UDPReceiver.hpp"

namespace fs = std::filesystem;

namespace {

constexpr size_t kTimestampSize = sizeof(uint64_t);

auto IsValidMessageLength(uint16_t length_) -> bool { return length_ == 38 || length_ == 45; }

// write() the whole range, retrying on EINTR and short writes.
auto WriteAll(int fd_, const char *data_, size_t length_) -> bool {
    while (length_ > 0) {
        ssize_t n = ::write(fd_, data_, length_);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        data_ += n;
        length_ -= static_cast<size_t>(n);
    }
    return true;
}

}  // namespace

FileWriter::FileWriter(const std::string &date_folder_, uint16_t stream_id_, const std::string &derivative_,
                       size_t buffer_bytes_, int64_t flush_interval_ns_, StreamStats &stats_)
    : _m_derivative(derivative_),
      _m_stream(stream_id_),
      _m_buffer(buffer_bytes_),
      _m_flush_interval_ns(flush_interval_ns_),
      _m_stats(stats_) {
    const std::string data_dir = date_folder_ + "/data";
    const std::string gap_dir  = date_folder_ + "/missinglog";
    fs::create_directories(data_dir);
    fs::create_directories(gap_dir);

    const std::string name = _m_derivative + "_" + std::to_string(_m_stream);
    _m_data_path           = data_dir + "/" + name + "_data.bin";
    _m_gap_path            = gap_dir + "/" + name + ".csv";

    ResumeFromExistingFile();

    _m_data_fd = ::open(_m_data_path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (_m_data_fd < 0) {
        throw std::runtime_error("Failed to open " + _m_data_path + ": " + std::strerror(errno));
    }
    _m_gap_fd = ::open(_m_gap_path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (_m_gap_fd < 0) {
        throw std::runtime_error("Failed to open " + _m_gap_path + ": " + std::strerror(errno));
    }
    _m_last_flush_ns = MonotonicCoarseNs();
}

// If the recorder is restarted during the day, continue from the last recorded sequence instead of
// re-reporting 1..N as missing, and cut off a half-written record left by a crash so the file stays
// parseable by merge.
void FileWriter::ResumeFromExistingFile() {
    int fd = ::open(_m_data_path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return;  // fresh file

    std::vector<char> chunk(4 << 20);
    size_t            carry      = 0;     // bytes of an incomplete record kept at the start of chunk
    uint64_t          valid_end  = 0;     // file offset just past the last complete, valid record
    uint64_t          offset     = 0;     // file offset of chunk[0]
    uint32_t          last_seq   = 0;
    bool              found      = false;
    bool              corrupt    = false;

    while (!corrupt) {
        ssize_t n = ::read(fd, chunk.data() + carry, chunk.size() - carry);
        if (n < 0) {
            if (errno == EINTR) continue;
            ::close(fd);
            throw std::runtime_error("Failed to read " + _m_data_path + ": " + std::strerror(errno));
        }
        const size_t avail = carry + static_cast<size_t>(n);
        size_t       pos   = 0;
        while (avail - pos >= kTimestampSize + sizeof(StreamHeader)) {
            StreamHeader header{};
            std::memcpy(&header, chunk.data() + pos + kTimestampSize, sizeof(header));
            if (!IsValidMessageLength(header._msglength)) {
                corrupt = true;
                break;
            }
            const size_t record = kTimestampSize + header._msglength;
            if (avail - pos < record) break;
            last_seq = header._sequenceNumber;
            found    = true;
            pos += record;
            valid_end = offset + pos;
        }
        if (n == 0 || corrupt) break;
        carry = avail - pos;
        std::memmove(chunk.data(), chunk.data() + pos, carry);
        offset += pos;
    }

    struct stat st{};
    fstat(fd, &st);
    ::close(fd);

    if (static_cast<uint64_t>(st.st_size) != valid_end) {
        std::cerr << "[WARN] " << _m_data_path << ": " << (static_cast<uint64_t>(st.st_size) - valid_end)
                  << " trailing bytes are not a complete record (crash during previous run?) - truncating to "
                  << valid_end << " bytes" << std::endl;
        if (::truncate(_m_data_path.c_str(), static_cast<off_t>(valid_end)) != 0) {
            throw std::runtime_error("Failed to truncate " + _m_data_path + ": " + std::strerror(errno));
        }
    }
    _m_file_size = valid_end;

    if (found) {
        _m_expected_sequence_number = last_seq + 1;
        _m_stats.last_sequence.store(last_seq, std::memory_order_relaxed);
        std::cout << "[INFO] " << _m_derivative << "_" << _m_stream << ": resuming existing file, last recorded seq "
                  << last_seq << std::endl;
    }
}

void FileWriter::LogMissingSequence(uint32_t start_range_, uint32_t end_range_) {
    char line[32];
    int  len = std::snprintf(line, sizeof(line), "%u,%u\n", start_range_, end_range_);
    // O_APPEND + a single small write keeps each line intact even if another process is reading.
    if (!WriteAll(_m_gap_fd, line, static_cast<size_t>(len))) {
        Bump(_m_stats.write_errors);
        std::cerr << "[ERROR] " << _m_gap_path << ": failed to log gap " << start_range_ << "-" << end_range_ << ": "
                  << std::strerror(errno) << std::endl;
    }
    Bump(_m_stats.gap_events);
    Bump(_m_stats.missing_sequences, static_cast<uint64_t>(end_range_) - start_range_ + 1);
}

auto FileWriter::WriteMessage(uint32_t sequence_number_, uint64_t timestamp_, const char *data_, uint16_t length_)
    -> bool {
    if (sequence_number_ < _m_expected_sequence_number) {
        Bump(_m_stats.duplicates);  // already written, or already logged as missing for recovery
        return false;
    }
    if (sequence_number_ > _m_expected_sequence_number) {
        LogMissingSequence(_m_expected_sequence_number, sequence_number_ - 1);
    }

    if (_m_used + kTimestampSize + length_ > _m_buffer.size()) Flush();
    if (_m_used == 0) _m_first_seq_in_buffer = sequence_number_;
    Append(&timestamp_, kTimestampSize);
    Append(data_, length_);
    _m_last_seq_in_buffer = sequence_number_;

    _m_expected_sequence_number = sequence_number_ + 1;
    Bump(_m_stats.packets_written);
    Bump(_m_stats.bytes_written, kTimestampSize + length_);
    _m_stats.last_sequence.store(sequence_number_, std::memory_order_relaxed);
    return true;
}

void FileWriter::Append(const void *data_, size_t length_) {
    std::memcpy(_m_buffer.data() + _m_used, data_, length_);
    _m_used += length_;
}

void FileWriter::FlushIfDue(int64_t now_monotonic_ns_) {
    if (_m_used != 0 && now_monotonic_ns_ - _m_last_flush_ns >= _m_flush_interval_ns) Flush();
}

void FileWriter::Flush() {
    _m_last_flush_ns = MonotonicCoarseNs();
    if (_m_used == 0) return;

    if (WriteAll(_m_data_fd, _m_buffer.data(), _m_used)) {
        _m_file_size += _m_used;
    } else {
        // Disk full / IO error. Remove any partial record so the file stays parseable, and hand the
        // lost range to the recovery process via the missing log.
        const int err = errno;
        Bump(_m_stats.write_errors);
        std::cerr << "[ERROR] " << _m_data_path << ": write failed (" << std::strerror(err) << "), sequences "
                  << _m_first_seq_in_buffer << "-" << _m_last_seq_in_buffer << " logged as missing" << std::endl;
        if (::ftruncate(_m_data_fd, static_cast<off_t>(_m_file_size)) != 0) {
            std::cerr << "[ERROR] " << _m_data_path << ": ftruncate failed: " << std::strerror(errno) << std::endl;
        }
        LogMissingSequence(_m_first_seq_in_buffer, _m_last_seq_in_buffer);
    }
    _m_used = 0;
}

FileWriter::~FileWriter() {
    if (_m_data_fd >= 0) {
        Flush();
        ::close(_m_data_fd);
    }
    if (_m_gap_fd >= 0) ::close(_m_gap_fd);
}
