#ifndef FILEWRITER_H
#define FILEWRITER_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "StreamStats.hpp"

struct ZSTD_CCtx_s;

// On-disk format of the data file.
//   None : <name>_data.bin      plain records, readable by merge / validators directly.
//   Zstd : <name>_data.bin.zst  the same byte stream, zstd-compressed. `zstd -d` / `zstdcat` restores the
//                               exact .bin content. Written as a series of independent zstd frames, each
//                               holding only whole records, so a crash can damage at most the last frame.
enum class Compression { None, Zstd };

auto ParseCompression(const std::string &value_) -> Compression;
auto ToString(Compression compression_) -> const char *;

struct CompressionOptions {
    Compression type{Compression::None};
    int         level{3};  // zstd level, 1 (fastest) .. 19 (smallest)
};

// Writes one stream's packets and its missing-sequence log.
//
// <date_folder>/data/<DT>_<stream>_data.bin   (or _data.bin.zst when compressed)
//     repeated records: [uint64 recv_timestamp][raw NSE packet (38 or 45 bytes, starts with StreamHeader)]
// <date_folder>/missinglog/<DT>_<stream>.csv
//     one "start,end\n" line per gap (inclusive), written immediately so the recovery process can tail it.
//
// Not thread-safe: owned and used by exactly one writer (SPSC consumer) thread.
class FileWriter {
  public:
    // Uncompressed bytes per zstd frame. Small enough that a crash or a write error loses little,
    // large enough that the compression ratio is close to one big frame.
    static constexpr uint64_t kZstdFrameBytes = 4 << 20;

    FileWriter(const std::string &date_folder_, uint16_t stream_id_, const std::string &derivative_,
               size_t buffer_bytes_, int64_t flush_interval_ns_, const CompressionOptions &compression_,
               StreamStats &stats_);
    ~FileWriter();
    FileWriter(const FileWriter &)            = delete;
    FileWriter &operator=(const FileWriter &) = delete;

    // Returns false if the packet was a duplicate / late arrival and was not written.
    auto WriteMessage(uint32_t sequence_number_, uint64_t timestamp_, const char *data_, uint16_t length_) -> bool;

    // Called when the socket has been drained; flushes if enough time has passed since the last flush.
    // Log expected..last_sequence_ as missing (if any): sequences we know were received but never written,
    // e.g. dropped by a full SPSC queue just before shutdown, with no later packet to reveal the gap.
    void LogMissingUpTo(uint32_t last_sequence_);

    void FlushIfDue(int64_t now_monotonic_ns_);
    void Flush() { FlushImpl(false); }

    [[nodiscard]] auto ExpectedSequence() const -> uint32_t { return _m_expected_sequence_number; }
    [[nodiscard]] auto DataPath() const -> const std::string & { return _m_data_path; }

  private:
    struct CCtxDeleter {
        void operator()(ZSTD_CCtx_s *ctx_) const;
    };

    void LogMissingSequence(uint32_t start_range_, uint32_t end_range_);
    void ResumeFromExistingFile();
    auto ResumeFromCompressedFile(int fd_, std::vector<char> &salvage_) -> bool;
    void Append(const void *data_, size_t length_);
    void FlushImpl(bool close_frame_);
    void FlushRaw();
    void FlushCompressed(bool close_frame_);
    auto CompressAndWrite(const char *data_, size_t length_, bool end_frame_, std::string &error_) -> bool;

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

    // zstd state (Compression::Zstd only).
    CompressionOptions                        _m_compression;
    std::unique_ptr<ZSTD_CCtx_s, CCtxDeleter> _m_cctx;
    std::vector<char>                         _m_zstd_out;
    uint64_t                                  _m_frame_start{0};      // file offset where the open frame begins
    uint64_t                                  _m_frame_in{0};         // uncompressed bytes in the open frame
    uint32_t                                  _m_frame_first_seq{0};  // first sequence in the open frame

    uint32_t     _m_expected_sequence_number{1};
    StreamStats &_m_stats;
};

#endif  // FILEWRITER_H
