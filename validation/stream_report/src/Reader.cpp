#include "Reader.hpp"

#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <zstd.h>

#ifdef SR_HAVE_ZLIB
#include <zlib.h>
#endif

namespace sr {

namespace {

constexpr size_t kReadChunk = 1 << 20;

auto DetectCompression(const std::string &path_) -> Compression {
    std::array<unsigned char, 4> magic{};
    FILE *f = std::fopen(path_.c_str(), "rb");
    if (f == nullptr) return Compression::None;
    const size_t n = std::fread(magic.data(), 1, magic.size(), f);
    std::fclose(f);
    if (n >= 4 && magic[0] == 0x28 && magic[1] == 0xB5 && magic[2] == 0x2F && magic[3] == 0xFD) return Compression::Zstd;
    if (n >= 2 && magic[0] == 0x1F && magic[1] == 0x8B) return Compression::Gzip;
    return Compression::None;
}

class RawSource final : public ByteSource {
  public:
    explicit RawSource(const std::string &path_) : _m_file(std::fopen(path_.c_str(), "rb")) {
        if (_m_file == nullptr) {
            _m_error = "open: " + std::string(std::strerror(errno));
            return;
        }
        std::setvbuf(_m_file, nullptr, _IOFBF, kReadChunk);
    }
    ~RawSource() override {
        if (_m_file != nullptr) std::fclose(_m_file);
    }
    RawSource(const RawSource &)            = delete;
    RawSource &operator=(const RawSource &) = delete;

    auto Read(char *data_, size_t length_) -> size_t override {
        if (_m_file == nullptr) return 0;
        const size_t n = std::fread(data_, 1, length_, _m_file);
        if (n == 0 && std::ferror(_m_file) != 0) _m_error = "read: " + std::string(std::strerror(errno));
        return n;
    }

  private:
    FILE *_m_file;
};

class ZstdSource final : public ByteSource {
  public:
    explicit ZstdSource(const std::string &path_)
        : _m_file(std::fopen(path_.c_str(), "rb")), _m_dctx(ZSTD_createDCtx()), _m_in_buf(ZSTD_DStreamInSize()) {
        if (_m_file == nullptr) {
            _m_error = "open: " + std::string(std::strerror(errno));
            return;
        }
        if (_m_dctx == nullptr) _m_error = "ZSTD_createDCtx failed";
    }
    ~ZstdSource() override {
        if (_m_file != nullptr) std::fclose(_m_file);
        ZSTD_freeDCtx(_m_dctx);
    }
    ZstdSource(const ZstdSource &)            = delete;
    ZstdSource &operator=(const ZstdSource &) = delete;

    auto Read(char *data_, size_t length_) -> size_t override {
        if (_m_file == nullptr || _m_dctx == nullptr || !_m_error.empty()) return 0;
        ZSTD_outBuffer out{data_, length_, 0};
        while (out.pos == 0) {
            if (_m_in.pos == _m_in.size) {
                const size_t n = std::fread(_m_in_buf.data(), 1, _m_in_buf.size(), _m_file);
                if (n == 0) {
                    // End of file. A frame still open here means the file was cut off.
                    _m_truncated = _m_frame_open;
                    return 0;
                }
                _m_in = ZSTD_inBuffer{_m_in_buf.data(), n, 0};
            }
            const size_t rc = ZSTD_decompressStream(_m_dctx, &out, &_m_in);
            if (ZSTD_isError(rc)) {
                _m_error = std::string("zstd: ") + ZSTD_getErrorName(rc);
                return out.pos;
            }
            _m_frame_open = rc != 0;  // 0 = a frame just ended
        }
        return out.pos;
    }
    [[nodiscard]] auto Truncated() const -> bool override { return _m_truncated; }

  private:
    FILE              *_m_file;
    ZSTD_DCtx         *_m_dctx;
    std::vector<char>  _m_in_buf;
    ZSTD_inBuffer      _m_in{nullptr, 0, 0};
    bool               _m_frame_open{false};
    bool               _m_truncated{false};
};

#ifdef SR_HAVE_ZLIB
class GzipSource final : public ByteSource {
  public:
    explicit GzipSource(const std::string &path_) : _m_gz(gzopen(path_.c_str(), "rb")) {
        if (_m_gz == nullptr) {
            _m_error = "gzopen failed";
            return;
        }
        gzbuffer(_m_gz, kReadChunk);
    }
    ~GzipSource() override {
        if (_m_gz != nullptr) gzclose(_m_gz);
    }
    GzipSource(const GzipSource &)            = delete;
    GzipSource &operator=(const GzipSource &) = delete;

    auto Read(char *data_, size_t length_) -> size_t override {
        if (_m_gz == nullptr) return 0;
        const int n = gzread(_m_gz, data_, static_cast<unsigned>(length_));
        if (n < 0) {
            int         code = 0;
            const char *msg  = gzerror(_m_gz, &code);
            _m_error         = std::string("gzip: ") + (msg != nullptr ? msg : "error");
            return 0;
        }
        if (n == 0 && gzeof(_m_gz) == 0) _m_truncated = true;
        return static_cast<size_t>(n);
    }
    [[nodiscard]] auto Truncated() const -> bool override { return _m_truncated; }

  private:
    gzFile _m_gz;
    bool   _m_truncated{false};
};
#else
// Built without zlib headers: decode through the gzip command instead.
class GzipSource final : public ByteSource {
  public:
    explicit GzipSource(const std::string &path_) {
        std::string quoted = "'";
        for (char c : path_) quoted += (c == '\'') ? std::string("'\\''") : std::string(1, c);
        quoted += "'";
        const std::string cmd = "gzip -dc -- " + quoted + " 2>/dev/null";
        _m_pipe               = popen(cmd.c_str(), "r");
        if (_m_pipe == nullptr) _m_error = "could not run gzip";
    }
    ~GzipSource() override { Close(); }
    GzipSource(const GzipSource &)            = delete;
    GzipSource &operator=(const GzipSource &) = delete;

    auto Read(char *data_, size_t length_) -> size_t override {
        if (_m_pipe == nullptr) return 0;
        const size_t n = std::fread(data_, 1, length_, _m_pipe);
        if (n == 0) Close();
        return n;
    }
    [[nodiscard]] auto Truncated() const -> bool override { return _m_truncated; }

  private:
    void Close() {
        if (_m_pipe == nullptr) return;
        const int status = pclose(_m_pipe);
        _m_pipe          = nullptr;
        if (status != 0) _m_truncated = true;  // gzip reports "unexpected end of file" with a non-zero exit
    }
    FILE *_m_pipe{nullptr};
    bool  _m_truncated{false};
};
#endif

}  // namespace

auto ToString(Compression c_) -> const char * {
    switch (c_) {
    case Compression::Zstd: return "zstd";
    case Compression::Gzip: return "gzip";
    case Compression::None: break;
    }
    return "raw";
}

auto ResolveFile(const std::string &bin_path_) -> std::optional<ResolvedFile> {
    std::optional<ResolvedFile> found;
    for (const std::string &candidate : {bin_path_, bin_path_ + ".zst", bin_path_ + ".gz"}) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(candidate, ec)) continue;
        if (found) {
            found->other_formats.push_back(candidate);
            continue;
        }
        ResolvedFile f;
        f.path         = candidate;
        f.size_on_disk = std::filesystem::file_size(candidate, ec);
        f.compression  = DetectCompression(candidate);
        found          = f;
    }
    return found;
}

auto OpenSource(const ResolvedFile &file_) -> std::unique_ptr<ByteSource> {
    switch (file_.compression) {
    case Compression::Zstd: return std::make_unique<ZstdSource>(file_.path);
    case Compression::Gzip: return std::make_unique<GzipSource>(file_.path);
    case Compression::None: break;
    }
    return std::make_unique<RawSource>(file_.path);
}

}  // namespace sr
