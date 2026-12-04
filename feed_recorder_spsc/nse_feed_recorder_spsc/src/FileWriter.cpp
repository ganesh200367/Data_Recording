#include "FileWriter.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zstd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>

#include "Timestamping.hpp"
#include "NsePacket.hpp"

namespace fs = std::filesystem;

namespace {

constexpr size_t kTimestampSize = sizeof(uint64_t);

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

// read() up to length_ bytes, retrying on EINTR. Returns bytes read (0 = EOF); throws on error.
auto ReadSome(int fd_, char *data_, size_t length_, const std::string &path_) -> size_t {
    while (true) {
        ssize_t n = ::read(fd_, data_, length_);
        if (n >= 0) return static_cast<size_t>(n);
        if (errno != EINTR) throw std::runtime_error("Failed to read " + path_ + ": " + std::strerror(errno));
    }
}

struct ScanResult {
    size_t valid_bytes{0};  // length of the prefix made of complete, valid records
    bool   corrupt{false};  // stopped at a record with an impossible length
};

// Walk records from the start of data_. Updates last_seq_ / found_ for every complete valid record.
auto ScanRecords(const char *data_, size_t length_, uint32_t &last_seq_, bool &found_) -> ScanResult {
    ScanResult result;
    size_t     pos = 0;
    while (length_ - pos >= kTimestampSize + sizeof(StreamHeader)) {
        StreamHeader header{};
        std::memcpy(&header, data_ + pos + kTimestampSize, sizeof(header));
        if (!IsValidMessageLength(header._msglength)) {
            result.corrupt = true;
            break;
        }
        const size_t record = kTimestampSize + header._msglength;
        if (length_ - pos < record) break;
        last_seq_ = header._sequenceNumber;
        found_    = true;
        pos += record;
    }
    result.valid_bytes = pos;
    return result;
}

auto FileHasData(const std::string &path_) -> bool {
    std::error_code ec;
    return fs::exists(path_, ec) && fs::file_size(path_, ec) > 0;
}

}  // namespace

auto ParseCompression(const std::string &value_) -> Compression {
    if (value_ == "none") return Compression::None;
    if (value_ == "zstd") return Compression::Zstd;
    throw std::invalid_argument("compression must be \"none\" or \"zstd\", got \"" + value_ + "\"");
}

auto ToString(Compression compression_) -> const char * {
    switch (compression_) {
        case Compression::None: return "none";
        case Compression::Zstd: return "zstd";
    }
    return "?";
}

void FileWriter::CCtxDeleter::operator()(ZSTD_CCtx_s *ctx_) const { ZSTD_freeCCtx(ctx_); }

FileWriter::FileWriter(const std::string &date_folder_, uint16_t stream_id_, const std::string &derivative_,
                       size_t buffer_bytes_, int64_t flush_interval_ns_, const CompressionOptions &compression_,
                       StreamStats &stats_)
    : _m_derivative(derivative_),
      _m_stream(stream_id_),
      _m_buffer(buffer_bytes_),
      _m_flush_interval_ns(flush_interval_ns_),
      _m_compression(compression_),
      _m_stats(stats_) {
    const std::string data_dir = date_folder_ + "/data";
    const std::string gap_dir  = date_folder_ + "/missinglog";
    fs::create_directories(data_dir);
    fs::create_directories(gap_dir);

    const std::string name       = _m_derivative + "_" + std::to_string(_m_stream);
    const std::string raw_path   = data_dir + "/" + name + "_data.bin";
    const std::string zstd_path  = raw_path + ".zst";
    const bool        compressed = _m_compression.type == Compression::Zstd;
    _m_data_path                 = compressed ? zstd_path : raw_path;
    _m_gap_path                  = gap_dir + "/" + name + ".csv";

    // Switching format mid-day would split the day across two files and the resume logic would not see
    // the other one, re-reporting everything as missing.
    const std::string &other = compressed ? raw_path : zstd_path;
    if (FileHasData(other)) {
        throw std::runtime_error("today's " + name + " data is already in " + other + " (recorded with compression=" +
                                 (compressed ? "none" : "zstd") +
                                 "). Restart with the same compression setting, or move that file away first.");
    }

    if (compressed) {
        _m_cctx.reset(ZSTD_createCCtx());
        if (!_m_cctx) throw std::runtime_error("ZSTD_createCCtx failed");
        size_t rc = ZSTD_CCtx_setParameter(_m_cctx.get(), ZSTD_c_compressionLevel, _m_compression.level);
        if (!ZSTD_isError(rc)) rc = ZSTD_CCtx_setParameter(_m_cctx.get(), ZSTD_c_checksumFlag, 1);
        if (ZSTD_isError(rc)) throw std::runtime_error(std::string("zstd setup: ") + ZSTD_getErrorName(rc));
        _m_zstd_out.resize(ZSTD_CStreamOutSize());
    }

    std::vector<char> salvage;
    if (compressed) {
        int fd = ::open(_m_data_path.c_str(), O_RDONLY | O_CLOEXEC);
        if (fd >= 0) {
            try {
                ResumeFromCompressedFile(fd, salvage);
            } catch (...) {
                ::close(fd);
                throw;
            }
            ::close(fd);
        }
    } else {
        ResumeFromExistingFile();
    }

    _m_data_fd = ::open(_m_data_path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (_m_data_fd < 0) {
        throw std::runtime_error("Failed to open " + _m_data_path + ": " + std::strerror(errno));
    }
    _m_gap_fd = ::open(_m_gap_path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (_m_gap_fd < 0) {
        throw std::runtime_error("Failed to open " + _m_gap_path + ": " + std::strerror(errno));
    }

    // Records recovered from a frame cut off by a crash go back on disk as one complete frame.
    if (!salvage.empty()) {
        std::string error;
        if (!CompressAndWrite(salvage.data(), salvage.size(), true, error)) {
            throw std::runtime_error("Failed to rewrite salvaged records to " + _m_data_path + ": " + error);
        }
        _m_frame_start = _m_file_size;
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

    try {
        while (!corrupt) {
            const size_t n     = ReadSome(fd, chunk.data() + carry, chunk.size() - carry, _m_data_path);
            const size_t avail = carry + n;
            const auto   scan  = ScanRecords(chunk.data(), avail, last_seq, found);
            corrupt            = scan.corrupt;
            valid_end          = offset + scan.valid_bytes;
            if (n == 0 || corrupt) break;
            carry = avail - scan.valid_bytes;
            std::memmove(chunk.data(), chunk.data() + scan.valid_bytes, carry);
            offset += scan.valid_bytes;
        }
    } catch (...) {
        ::close(fd);
        throw;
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

// Compressed counterpart of ResumeFromExistingFile. Decompresses the file frame by frame; everything up to
// the last complete, valid frame is kept as is. A damaged tail (frame cut off by a crash or a write error)
// is truncated, and the whole records that could still be decoded from it are returned in salvage_ to be
// rewritten as a fresh frame.
auto FileWriter::ResumeFromCompressedFile(int fd_, std::vector<char> &salvage_) -> bool {
    std::unique_ptr<ZSTD_DCtx, size_t (*)(ZSTD_DCtx *)> dctx(ZSTD_createDCtx(), ZSTD_freeDCtx);
    if (!dctx) throw std::runtime_error("ZSTD_createDCtx failed");

    std::vector<char> in_buf(4 << 20);
    std::vector<char> out_buf(ZSTD_DStreamOutSize());
    std::vector<char> frame;  // decompressed content of the frame being read
    frame.reserve(kZstdFrameBytes + _m_buffer.size());

    ZSTD_inBuffer in{in_buf.data(), 0, 0};
    uint64_t      in_offset = 0;  // file offset of in_buf[0]
    uint64_t      good_end  = 0;  // file offset just past the last complete, valid frame
    uint32_t      last_seq  = 0;
    bool          found     = false;
    std::string   problem;

    while (problem.empty()) {
        if (in.pos == in.size) {
            in_offset += in.size;
            const size_t n = ReadSome(fd_, in_buf.data(), in_buf.size(), _m_data_path);
            if (n == 0) break;
            in = ZSTD_inBuffer{in_buf.data(), n, 0};
        }
        ZSTD_outBuffer out{out_buf.data(), out_buf.size(), 0};
        const size_t   ret = ZSTD_decompressStream(dctx.get(), &out, &in);
        if (ZSTD_isError(ret)) {
            problem = ZSTD_getErrorName(ret);
            break;
        }
        frame.insert(frame.end(), out_buf.data(), out_buf.data() + out.pos);
        if (ret == 0) {  // frame finished and its checksum verified
            uint32_t   seq   = last_seq;
            bool       f     = found;
            const auto scan  = ScanRecords(frame.data(), frame.size(), seq, f);
            if (scan.corrupt || scan.valid_bytes != frame.size()) {
                problem = "frame does not hold whole, valid records";
                break;
            }
            last_seq = seq;
            found    = f;
            good_end = in_offset + in.pos;
            frame.clear();
        }
    }

    struct stat st{};
    fstat(fd_, &st);
    const auto file_size = static_cast<uint64_t>(st.st_size);

    if (file_size != good_end) {
        // Keep whatever whole records the damaged frame still yielded.
        const auto scan = ScanRecords(frame.data(), frame.size(), last_seq, found);
        salvage_.assign(frame.begin(), frame.begin() + static_cast<std::ptrdiff_t>(scan.valid_bytes));
        std::cerr << "[WARN] " << _m_data_path << ": last " << (file_size - good_end)
                  << " bytes are an unfinished or damaged zstd frame ("
                  << (problem.empty() ? "cut off, crash during previous run?" : problem) << ") - truncating to "
                  << good_end << " bytes and rewriting the " << salvage_.size()
                  << " bytes of whole records recovered from it" << std::endl;
        if (::truncate(_m_data_path.c_str(), static_cast<off_t>(good_end)) != 0) {
            throw std::runtime_error("Failed to truncate " + _m_data_path + ": " + std::strerror(errno));
        }
    }
    _m_file_size  = good_end;
    _m_frame_start = good_end;

    if (found) {
        _m_expected_sequence_number = last_seq + 1;
        _m_stats.last_sequence.store(last_seq, std::memory_order_relaxed);
        std::cout << "[INFO] " << _m_derivative << "_" << _m_stream << ": resuming existing file, last recorded seq "
                  << last_seq << std::endl;
    }
    return found;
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

void FileWriter::LogMissingUpTo(uint32_t last_sequence_) {
    if (last_sequence_ < _m_expected_sequence_number) return;
    LogMissingSequence(_m_expected_sequence_number, last_sequence_);
    _m_expected_sequence_number = last_sequence_ + 1;
}

void FileWriter::Append(const void *data_, size_t length_) {
    std::memcpy(_m_buffer.data() + _m_used, data_, length_);
    _m_used += length_;
}

void FileWriter::FlushIfDue(int64_t now_monotonic_ns_) {
    if (_m_used != 0 && now_monotonic_ns_ - _m_last_flush_ns >= _m_flush_interval_ns) Flush();
}

void FileWriter::FlushImpl(bool close_frame_) {
    _m_last_flush_ns = MonotonicCoarseNs();
    if (_m_compression.type == Compression::Zstd) {
        FlushCompressed(close_frame_);
    } else {
        FlushRaw();
    }
}

void FileWriter::FlushRaw() {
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

// Each flush pushes the buffered records through the open zstd frame and writes the output, so flushed
// data is on disk and decodable just like in raw mode. The frame is closed once it holds kZstdFrameBytes
// (or on shutdown), which bounds what a crash or write error can affect to the last ~4 MB of records.
void FileWriter::FlushCompressed(bool close_frame_) {
    if (_m_used == 0 && !(close_frame_ && _m_frame_in > 0)) return;

    if (_m_frame_in == 0) _m_frame_first_seq = _m_first_seq_in_buffer;
    const bool  end_frame = close_frame_ || _m_frame_in + _m_used >= kZstdFrameBytes;
    std::string error;
    if (CompressAndWrite(_m_buffer.data(), _m_used, end_frame, error)) {
        _m_frame_in += _m_used;
        if (end_frame) {
            _m_frame_in    = 0;
            _m_frame_start = _m_file_size;
        }
    } else {
        // The open frame now has a hole in it, so nothing after it could be decoded. Drop the whole frame,
        // start a fresh one, and hand every sequence that was in it to the recovery process.
        Bump(_m_stats.write_errors);
        std::cerr << "[ERROR] " << _m_data_path << ": " << error << ", sequences " << _m_frame_first_seq << "-"
                  << _m_last_seq_in_buffer << " (current zstd frame) logged as missing" << std::endl;
        if (::ftruncate(_m_data_fd, static_cast<off_t>(_m_frame_start)) != 0) {
            std::cerr << "[ERROR] " << _m_data_path << ": ftruncate failed: " << std::strerror(errno) << std::endl;
        }
        _m_file_size = _m_frame_start;
        ZSTD_CCtx_reset(_m_cctx.get(), ZSTD_reset_session_only);
        LogMissingSequence(_m_frame_first_seq, _m_last_seq_in_buffer);
        _m_frame_in = 0;
    }
    _m_used = 0;
}

auto FileWriter::CompressAndWrite(const char *data_, size_t length_, bool end_frame_, std::string &error_) -> bool {
    ZSTD_inBuffer           in{data_, length_, 0};
    const ZSTD_EndDirective mode = end_frame_ ? ZSTD_e_end : ZSTD_e_flush;
    while (true) {
        ZSTD_outBuffer out{_m_zstd_out.data(), _m_zstd_out.size(), 0};
        const size_t   remaining = ZSTD_compressStream2(_m_cctx.get(), &out, &in, mode);
        if (ZSTD_isError(remaining)) {
            error_ = std::string("zstd compression failed (") + ZSTD_getErrorName(remaining) + ")";
            return false;
        }
        if (out.pos > 0) {
            if (!WriteAll(_m_data_fd, _m_zstd_out.data(), out.pos)) {
                error_ = std::string("write failed (") + std::strerror(errno) + ")";
                return false;
            }
            _m_file_size += out.pos;
        }
        if (remaining == 0) return true;  // all input consumed and flushed (frame closed if end_frame_)
    }
}

FileWriter::~FileWriter() {
    if (_m_data_fd >= 0) {
        FlushImpl(true);
        ::close(_m_data_fd);
    }
    if (_m_gap_fd >= 0) ::close(_m_gap_fd);
}
