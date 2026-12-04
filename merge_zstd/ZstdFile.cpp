#include "ZstdFile.hpp"

#include <zstd.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {

constexpr size_t   kDecodeChunk = 1u << 20;   // decoded bytes added to the window per step
constexpr uint64_t kFrameBytes  = 64u << 20;  // output: close a zstd frame every 64 MB of input

}  // namespace

auto ParseFileFormat(const std::string &value_) -> FileFormat {
    if (value_ == "none" || value_ == "raw") return FileFormat::Raw;
    if (value_ == "zstd") return FileFormat::Zstd;
    throw std::invalid_argument("compression must be \"none\" or \"zstd\", got \"" + value_ + "\"");
}

auto ToString(FileFormat format_) -> const char * {
    switch (format_) {
        case FileFormat::Raw: return "none";
        case FileFormat::Zstd: return "zstd";
    }
    return "?";
}

auto ResolveInput(const std::string &bin_path_, std::string &path_, FileFormat &format_, std::string &error_)
    -> bool {
    std::error_code   ec;
    const std::string zst  = bin_path_ + ".zst";
    const bool        hasBin = std::filesystem::exists(bin_path_, ec);
    const bool        hasZst = std::filesystem::exists(zst, ec);
    if (hasBin && hasZst) {
        error_ = "both " + bin_path_ + " and " + zst + " exist; remove the one that is not today's data";
        return false;
    }
    if (!hasBin && !hasZst) {
        error_ = "neither " + bin_path_ + " nor " + zst + " exists";
        return false;
    }
    path_   = hasBin ? bin_path_ : zst;
    format_ = hasBin ? FileFormat::Raw : FileFormat::Zstd;
    return true;
}

// ---------------------------------------------------------------- InputFile

void InputFile::DCtxDeleter::operator()(ZSTD_DCtx_s *ctx_) const { ZSTD_freeDCtx(ctx_); }

InputFile::InputFile()  = default;
InputFile::~InputFile() = default;

auto InputFile::open(const std::string &path_, FileFormat format_) -> bool {
    _m_format = format_;
    if (_m_format == FileFormat::Raw) {
        _m_raw.open(path_, std::ios::binary);
        return _m_raw.is_open();
    }
    _m_path = path_;
    _m_src.open(path_, std::ios::binary);
    if (!_m_src.is_open()) return false;
    _m_dctx.reset(ZSTD_createDCtx());
    if (!_m_dctx) return false;
    _m_in.resize(ZSTD_DStreamInSize() * 8);
    _m_open = true;
    return true;
}

auto InputFile::is_open() const -> bool { return _m_format == FileFormat::Raw ? _m_raw.is_open() : _m_open; }

void InputFile::close() {
    if (_m_format == FileFormat::Raw) {
        _m_raw.close();
        return;
    }
    _m_src.close();
    _m_open = false;
    _m_window.clear();
    _m_window.shrink_to_fit();
}

auto InputFile::Decode() -> bool {
    if (_m_src_done) return false;
    const size_t old = _m_window.size();
    // Small files (e.g. recovery) stay small; a big file gets its full window once, instead of repeated
    // doubling up to twice the size.
    if (old >= 4 * kDecodeChunk && _m_window.capacity() < 2 * kKeepBytes + kDecodeChunk) {
        _m_window.reserve(2 * kKeepBytes + kDecodeChunk);
    }
    _m_window.resize(old + kDecodeChunk);
    ZSTD_outBuffer out{_m_window.data() + old, kDecodeChunk, 0};

    while (out.pos == 0) {
        if (_m_in_pos == _m_in_size) {
            _m_src.read(_m_in.data(), static_cast<std::streamsize>(_m_in.size()));
            _m_in_size = static_cast<size_t>(_m_src.gcount());
            _m_in_pos  = 0;
            if (_m_in_size == 0) {
                if (_m_last_ret != 0 && !_m_warned) {
                    _m_warned = true;
                    std::cerr << "[WARNING] " << _m_path
                              << ": last zstd frame is cut off (recorder crashed and was not restarted?) - "
                                 "using the data up to that point"
                              << std::endl;
                }
                _m_src_done = true;
                break;
            }
        }
        ZSTD_inBuffer in{_m_in.data(), _m_in_size, _m_in_pos};
        const size_t  ret = ZSTD_decompressStream(_m_dctx.get(), &out, &in);
        _m_in_pos         = in.pos;
        if (ZSTD_isError(ret)) {
            if (!_m_warned) {
                _m_warned = true;
                std::cerr << "[WARNING] " << _m_path << ": zstd data is damaged (" << ZSTD_getErrorName(ret)
                          << ") - using the data up to that point" << std::endl;
            }
            _m_src_done = true;
            break;
        }
        _m_last_ret = ret;
    }
    _m_window.resize(old + out.pos);
    return out.pos > 0;
}

void InputFile::Trim() {
    if (_m_cursor <= 2 * kKeepBytes) return;
    const size_t drop = _m_cursor - kKeepBytes;
    _m_window.erase(_m_window.begin(), _m_window.begin() + static_cast<std::ptrdiff_t>(drop));
    _m_window_start += drop;
    _m_cursor -= drop;
}

void InputFile::Restart() {
    ++_m_restarts;
    ZSTD_DCtx_reset(_m_dctx.get(), ZSTD_reset_session_only);
    _m_src.clear();
    _m_src.seekg(0);
    _m_in_pos = _m_in_size = 0;
    _m_window.clear();
    _m_window_start = 0;
    _m_cursor       = 0;
    _m_src_done     = false;
    _m_last_ret     = 0;
}

auto InputFile::read(char *data_, std::streamsize length_) -> InputFile & {
    if (_m_format == FileFormat::Raw) {
        _m_raw.read(data_, length_);
        return *this;
    }
    if (_m_fail || !_m_open) {  // like std::istream: a failed stream reads nothing
        _m_fail = true;
        return *this;
    }
    Trim();
    auto wanted = static_cast<size_t>(std::max<std::streamsize>(length_, 0));
    while (wanted > 0) {
        if (_m_cursor == _m_window.size() && !Decode()) break;
        const size_t n = std::min(wanted, _m_window.size() - _m_cursor);
        std::memcpy(data_, _m_window.data() + _m_cursor, n);
        data_ += n;
        _m_cursor += n;
        wanted -= n;
    }
    if (wanted > 0) {  // like std::istream: short read at end of data sets eofbit and failbit
        _m_eof  = true;
        _m_fail = true;
    }
    return *this;
}

InputFile::operator bool() const { return _m_format == FileFormat::Raw ? static_cast<bool>(_m_raw) : !_m_fail; }

auto InputFile::eof() const -> bool { return _m_format == FileFormat::Raw ? _m_raw.eof() : _m_eof; }

void InputFile::clear() {
    if (_m_format == FileFormat::Raw) {
        _m_raw.clear();
        return;
    }
    _m_eof = _m_fail = false;
}

auto InputFile::tellg() -> std::streampos {
    if (_m_format == FileFormat::Raw) return _m_raw.tellg();
    if (_m_fail || !_m_open) return std::streampos(-1);
    return std::streampos(static_cast<std::streamoff>(_m_window_start + _m_cursor));
}

auto InputFile::seekg(std::streampos position_) -> InputFile & {
    if (_m_format == FileFormat::Raw) {
        _m_raw.seekg(position_);
        return *this;
    }
    _m_eof = false;  // like std::istream::seekg (C++11): clears eofbit first, then fails if failbit is set
    if (_m_fail || !_m_open) {
        _m_fail = true;
        return *this;
    }
    const auto off = static_cast<std::streamoff>(position_);
    if (off < 0) {
        _m_fail = true;
        return *this;
    }
    const auto target = static_cast<uint64_t>(off);
    if (target < _m_window_start) Restart();  // older than the window: decode again from the start
    while (target > _m_window_start + _m_window.size()) {
        _m_cursor = _m_window.size();
        Trim();
        if (!Decode()) {
            _m_fail = true;  // past the end of the data
            return *this;
        }
    }
    _m_cursor = static_cast<size_t>(target - _m_window_start);
    return *this;
}

// ---------------------------------------------------------------- OutputFile

void OutputFile::CCtxDeleter::operator()(ZSTD_CCtx_s *ctx_) const { ZSTD_freeCCtx(ctx_); }

OutputFile::~OutputFile() { close(); }

auto OutputFile::open(const std::string &bin_path_, const OutputOptions &options_) -> bool {
    _m_options             = options_;
    const bool compressed  = _m_options.format == FileFormat::Zstd;
    const std::string zst  = bin_path_ + ".zst";
    _m_path                = compressed ? zst : bin_path_;

    std::error_code    ec;
    const std::string &stale = compressed ? bin_path_ : zst;
    if (std::filesystem::exists(stale, ec) && std::filesystem::remove(stale, ec)) {
        std::cout << "[WARNING] removed " << stale << " left by an earlier run in the other format" << std::endl;
    }

    if (compressed) {
        _m_cctx.reset(ZSTD_createCCtx());
        if (!_m_cctx) return false;
        size_t rc = ZSTD_CCtx_setParameter(_m_cctx.get(), ZSTD_c_compressionLevel, _m_options.level);
        if (!ZSTD_isError(rc)) rc = ZSTD_CCtx_setParameter(_m_cctx.get(), ZSTD_c_checksumFlag, 1);
        if (ZSTD_isError(rc)) {
            std::cerr << "[ERROR] zstd setup: " << ZSTD_getErrorName(rc) << std::endl;
            return false;
        }
        _m_out.resize(ZSTD_CStreamOutSize());
    }
    _m_file.open(_m_path, std::ios::binary | std::ios::trunc);
    return _m_file.is_open();
}

auto OutputFile::write(const char *data_, std::streamsize length_) -> OutputFile & {
    if (!_m_file.is_open() || length_ <= 0) return *this;
    if (_m_options.format == FileFormat::Raw) {
        _m_file.write(data_, length_);
        return *this;
    }
    const auto n = static_cast<size_t>(length_);
    _m_frame_in += n;
    _m_total_in += n;
    const bool endFrame = _m_frame_in >= kFrameBytes;
    if (endFrame) _m_frame_in = 0;
    if (!Compress(data_, n, endFrame)) _m_failed = true;
    return *this;
}

auto OutputFile::Compress(const char *data_, size_t length_, bool end_frame_) -> bool {
    ZSTD_inBuffer           in{data_, length_, 0};
    const ZSTD_EndDirective mode = end_frame_ ? ZSTD_e_end : ZSTD_e_continue;
    while (true) {
        ZSTD_outBuffer out{_m_out.data(), _m_out.size(), 0};
        const size_t   remaining = ZSTD_compressStream2(_m_cctx.get(), &out, &in, mode);
        if (ZSTD_isError(remaining)) {
            std::cerr << "[ERROR] zstd compression failed for " << _m_path << ": " << ZSTD_getErrorName(remaining)
                      << std::endl;
            return false;
        }
        if (out.pos > 0) {
            _m_file.write(_m_out.data(), static_cast<std::streamsize>(out.pos));
            if (!_m_file) {
                std::cerr << "[ERROR] Error writing to " << _m_path << std::endl;
                return false;
            }
        }
        if (end_frame_ ? remaining == 0 : in.pos == in.size) return true;
    }
}

auto OutputFile::close() -> bool {
    if (!_m_file.is_open()) return !_m_failed;
    // An empty output still gets one (empty) frame, so it is a valid .zst file.
    if (_m_options.format == FileFormat::Zstd && (_m_frame_in > 0 || _m_total_in == 0)) {
        _m_frame_in = 0;
        if (!Compress(nullptr, 0, true)) _m_failed = true;
    }
    _m_file.close();
    if (_m_file.fail()) _m_failed = true;
    if (_m_failed) std::cerr << "[ERROR] output " << _m_path << " may be incomplete" << std::endl;
    return !_m_failed;
}
