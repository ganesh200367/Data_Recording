#include "../include/OutputWriter.hpp"

#include <zstd.h>

#include <filesystem>
#include <stdexcept>

#include "../include/Logger.hpp"

auto ParseOutputFormat(const std::string &value_) -> OutputFormat {
    if (value_ == "none" || value_ == "raw") return OutputFormat::Raw;
    if (value_ == "zstd") return OutputFormat::Zstd;
    throw std::invalid_argument("compression must be \"none\" or \"zstd\", got \"" + value_ + "\"");
}

auto ToString(OutputFormat format_) -> const char * {
    switch (format_) {
        case OutputFormat::Raw: return "none";
        case OutputFormat::Zstd: return "zstd";
    }
    return "?";
}

void OutputWriter::CCtxDeleter::operator()(ZSTD_CCtx_s *ctx_) const { ZSTD_freeCCtx(ctx_); }

OutputWriter::OutputWriter(const std::string &bin_path_, const OutputOptions &options_) : _m_options(options_) {
    const bool        compressed = _m_options.format == OutputFormat::Zstd;
    const std::string zst_path   = bin_path_ + ".zst";
    _m_path                      = compressed ? zst_path : bin_path_;

    std::error_code   ec;
    const std::string &stale = compressed ? bin_path_ : zst_path;
    if (!_m_options.append && std::filesystem::exists(stale, ec) && std::filesystem::remove(stale, ec)) {
        LOG(WARNING, "[WARNING] removed {} left by an earlier run in the other format", stale);
    }

    if (compressed) {
        _m_cctx.reset(ZSTD_createCCtx());
        if (!_m_cctx) throw std::runtime_error("ZSTD_createCCtx failed");
        size_t rc = ZSTD_CCtx_setParameter(_m_cctx.get(), ZSTD_c_compressionLevel, _m_options.level);
        if (!ZSTD_isError(rc)) rc = ZSTD_CCtx_setParameter(_m_cctx.get(), ZSTD_c_checksumFlag, 1);
        if (ZSTD_isError(rc)) throw std::runtime_error(std::string("zstd setup: ") + ZSTD_getErrorName(rc));
        _m_zstd_out.resize(ZSTD_CStreamOutSize());
    }

    _m_file.open(_m_path, std::ios::binary | (_m_options.append ? std::ios::app : std::ios::trunc));
}

OutputWriter::~OutputWriter() { Close(); }

auto OutputWriter::Write(const char *data_, size_t length_) -> bool {
    if (length_ == 0) return true;
    _m_bytes_in += length_;
    if (_m_options.format == OutputFormat::Raw) return WriteFile(data_, length_);
    _m_frame_in += length_;
    return Compress(data_, length_, false);
}

auto OutputWriter::EndFrame() -> bool {
    if (!_m_file.is_open()) return false;
    if (_m_options.format == OutputFormat::Raw) {
        _m_file.flush();
        return static_cast<bool>(_m_file);
    }
    if (_m_frame_in == 0) return true;  // nothing since the last frame: don't write an empty one
    _m_frame_in = 0;
    if (!Compress(nullptr, 0, true)) return false;
    _m_file.flush();
    return static_cast<bool>(_m_file);
}

auto OutputWriter::Close() -> bool {
    if (!_m_file.is_open()) return true;
    const bool ok = EndFrame();
    _m_file.close();
    return ok && !_m_file.fail();
}

auto OutputWriter::Compress(const char *data_, size_t length_, bool end_frame_) -> bool {
    if (!_m_file.is_open()) return false;
    ZSTD_inBuffer           in{data_, length_, 0};
    const ZSTD_EndDirective mode = end_frame_ ? ZSTD_e_end : ZSTD_e_continue;
    while (true) {
        ZSTD_outBuffer out{_m_zstd_out.data(), _m_zstd_out.size(), 0};
        const size_t   remaining = ZSTD_compressStream2(_m_cctx.get(), &out, &in, mode);
        if (ZSTD_isError(remaining)) {
            LOG(ERROR, "zstd compression failed for {}: {}", _m_path, ZSTD_getErrorName(remaining));
            return false;
        }
        if (out.pos > 0 && !WriteFile(_m_zstd_out.data(), out.pos)) return false;
        // e_continue: done once all input is taken in (zstd may hold some back until later).
        // e_end: done once the frame is completely written out.
        if (end_frame_ ? remaining == 0 : in.pos == in.size) return true;
    }
}

auto OutputWriter::WriteFile(const char *data_, size_t length_) -> bool {
    if (!_m_file.is_open()) return false;
    _m_file.write(data_, static_cast<std::streamsize>(length_));
    if (!_m_file) {
        LOG(ERROR, "Error writing to {}", _m_path);
        return false;
    }
    _m_bytes_out += length_;
    return true;
}
