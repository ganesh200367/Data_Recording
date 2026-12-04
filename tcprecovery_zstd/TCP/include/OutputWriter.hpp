#ifndef OUTPUT_WRITER_HPP
#define OUTPUT_WRITER_HPP

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

struct ZSTD_CCtx_s;

// Format of the recovery output file.
//   Raw  : <name>.bin      the bytes received from the NSE recovery server, as is.
//   Zstd : <name>.bin.zst  the same bytes, zstd-compressed. `zstd -d` / `zstdcat` gives back the exact .bin.
enum class OutputFormat { Raw, Zstd };

auto ParseOutputFormat(const std::string &value_) -> OutputFormat;
auto ToString(OutputFormat format_) -> const char *;

struct OutputOptions {
    OutputFormat format{OutputFormat::Raw};
    int          level{3};  // zstd level, 1 (fastest) .. 19 (smallest)
    bool         append{false};  // add to an existing file instead of truncating it (range_mode "skip_first")
};

// Writes one recovery output file, plain or zstd-compressed.
//
// With zstd, EndFrame() closes the current zstd frame. TCPRecovery calls it after every completed recovery
// request, so if the process dies part-way, every request finished before that point still decodes.
class OutputWriter {
  public:
    // bin_path_ is the plain-file path (".bin"); with Zstd the file written is bin_path_ + ".zst".
    // The file is truncated. A leftover file of the other format from an earlier run is removed, so the
    // recovery folder never holds two different versions of the same stream.
    // With options_.append the file is appended to and nothing is removed. Appended zstd output is a new
    // frame after the existing ones, and concatenated frames decode as one stream.
    OutputWriter(const std::string &bin_path_, const OutputOptions &options_);
    ~OutputWriter();
    OutputWriter(const OutputWriter &)            = delete;
    OutputWriter &operator=(const OutputWriter &) = delete;

    [[nodiscard]] auto IsOpen() const -> bool { return _m_file.is_open(); }
    [[nodiscard]] auto Path() const -> const std::string & { return _m_path; }
    [[nodiscard]] auto BytesIn() const -> uint64_t { return _m_bytes_in; }
    [[nodiscard]] auto BytesOut() const -> uint64_t { return _m_bytes_out; }

    auto Write(const char *data_, size_t length_) -> bool;
    auto EndFrame() -> bool;  // zstd: finish the open frame; raw: flush
    auto Close() -> bool;     // finish and close; safe to call more than once

  private:
    struct CCtxDeleter {
        void operator()(ZSTD_CCtx_s *ctx_) const;
    };

    auto Compress(const char *data_, size_t length_, bool end_frame_) -> bool;
    auto WriteFile(const char *data_, size_t length_) -> bool;

    std::string                               _m_path;
    OutputOptions                             _m_options;
    std::ofstream                             _m_file;
    std::unique_ptr<ZSTD_CCtx_s, CCtxDeleter> _m_cctx;
    std::vector<char>                         _m_zstd_out;
    uint64_t                                  _m_frame_in{0};  // uncompressed bytes in the open frame
    uint64_t                                  _m_bytes_in{0};
    uint64_t                                  _m_bytes_out{0};
};

#endif  // OUTPUT_WRITER_HPP
