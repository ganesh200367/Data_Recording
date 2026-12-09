#ifndef ZSTD_FILE_HPP
#define ZSTD_FILE_HPP

// Plain-or-zstd file access for merge.
//
// InputFile mimics the part of std::ifstream that TbtDataProcessor uses (read, operator bool, eof, clear,
// tellg, seekg) with exactly the same flag behaviour, so the merge logic runs unchanged on either a plain
// .bin or a .bin.zst file. tellg/seekg positions are offsets in the *decompressed* data.
//
// A zstd file can only be decoded forwards. InputFile keeps the last kKeepBytes of decoded data in memory,
// so seeking back (merge rewinds one record at a time) is served from memory. A seek further back than that
// restarts decoding from the start of the file: slow, but still correct.

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <memory>
#include <string>
#include <vector>

struct ZSTD_DCtx_s;
struct ZSTD_CCtx_s;

enum class FileFormat { Raw, Zstd };

auto ParseFileFormat(const std::string &value_) -> FileFormat;  // "none" / "raw" / "zstd"
auto ToString(FileFormat format_) -> const char *;

struct OutputOptions {
    FileFormat format{FileFormat::Raw};
    int        level{3};  // zstd level 1 (fastest) .. 19 (smallest)
};

// Finds the input for a ".bin" path: the plain file or "<path>.zst". Returns false (with error_ set) if
// neither exists, or if both exist and it is unclear which one is today's data.
auto ResolveInput(const std::string &bin_path_, std::string &path_, FileFormat &format_, std::string &error_) -> bool;

class InputFile {
  public:
#ifdef MERGE_ZSTD_KEEP_BYTES
    static constexpr size_t kKeepBytes = MERGE_ZSTD_KEEP_BYTES;  // test builds shrink the window
#else
    static constexpr size_t kKeepBytes = 32u << 20;
#endif

    InputFile();
    ~InputFile();
    InputFile(const InputFile &)            = delete;
    InputFile &operator=(const InputFile &) = delete;

    auto open(const std::string &path_, FileFormat format_) -> bool;
    [[nodiscard]] auto is_open() const -> bool;
    void close();

    auto read(char *data_, std::streamsize length_) -> InputFile &;
    explicit operator bool() const;
    [[nodiscard]] auto eof() const -> bool;
    void clear();
    auto tellg() -> std::streampos;
    auto seekg(std::streampos position_) -> InputFile &;

    [[nodiscard]] auto Restarts() const -> uint64_t { return _m_restarts; }

  private:
    struct DCtxDeleter {
        void operator()(ZSTD_DCtx_s *ctx_) const;
    };

    auto Decode() -> bool;  // append more decoded bytes to the window; false at end of data
    void Restart();
    void Trim();

    FileFormat    _m_format{FileFormat::Raw};
    std::ifstream _m_raw;  // FileFormat::Raw: used directly, so behaviour is std::ifstream's own

    // FileFormat::Zstd
    std::string                               _m_path;
    std::ifstream                             _m_src;  // compressed bytes
    bool                                      _m_open{false};
    std::unique_ptr<ZSTD_DCtx_s, DCtxDeleter> _m_dctx;
    std::vector<char>                         _m_in;
    size_t                                    _m_in_pos{0};
    size_t                                    _m_in_size{0};
    std::vector<char>                         _m_window;      // decoded bytes [window_start, window_start + size)
    uint64_t                                  _m_window_start{0};
    size_t                                    _m_cursor{0};   // read position inside _m_window
    bool                                      _m_src_done{false};
    size_t                                    _m_last_ret{0};  // 0 = last frame was complete
    bool                                      _m_warned{false};
    bool                                      _m_eof{false};
    bool                                      _m_fail{false};
    uint64_t                                  _m_restarts{0};
};

class OutputFile {
  public:
    OutputFile() = default;
    ~OutputFile();
    OutputFile(const OutputFile &)            = delete;
    OutputFile &operator=(const OutputFile &) = delete;

    // bin_path_ is the plain ".bin" path; with zstd the file is bin_path_ + ".zst". Truncates the file and
    // removes a leftover output of the other format, so a folder never holds two versions of one stream.
    auto open(const std::string &bin_path_, const OutputOptions &options_) -> bool;
    [[nodiscard]] auto is_open() const -> bool { return _m_file.is_open(); }
    [[nodiscard]] auto Path() const -> const std::string & { return _m_path; }

    auto write(const char *data_, std::streamsize length_) -> OutputFile &;
    auto close() -> bool;  // finishes the zstd frame; safe to call more than once

  private:
    struct CCtxDeleter {
        void operator()(ZSTD_CCtx_s *ctx_) const;
    };

    auto Compress(const char *data_, size_t length_, bool end_frame_) -> bool;

    std::string                               _m_path;
    OutputOptions                             _m_options;
    std::ofstream                             _m_file;
    std::unique_ptr<ZSTD_CCtx_s, CCtxDeleter> _m_cctx;
    std::vector<char>                         _m_out;
    uint64_t                                  _m_frame_in{0};
    uint64_t                                  _m_total_in{0};
    bool                                      _m_failed{false};
};

#endif  // ZSTD_FILE_HPP
