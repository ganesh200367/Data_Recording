#pragma once
// Sequential reading of plain, zstd (.zst) and gzip (.gz) files.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace sr {

enum class Compression { None, Zstd, Gzip };

auto ToString(Compression c_) -> const char *;

struct ResolvedFile {
    std::string              path;
    Compression              compression{Compression::None};
    uint64_t                 size_on_disk{0};
    std::vector<std::string> other_formats;  // other existing variants of the same file (should not happen)
};

// Looks for bin_path_, bin_path_ + ".zst" and bin_path_ + ".gz" (in that order) and detects the format
// from the file's first bytes, not its name.
auto ResolveFile(const std::string &bin_path_) -> std::optional<ResolvedFile>;

class ByteSource {
  public:
    virtual ~ByteSource() = default;
    // Up to length_ decoded bytes; 0 at the end of the data or on error (see Error()).
    virtual auto Read(char *data_, size_t length_) -> size_t = 0;
    // The compressed stream ended in the middle of a frame (e.g. writer killed).
    [[nodiscard]] virtual auto Truncated() const -> bool { return false; }
    [[nodiscard]] auto Error() const -> const std::string & { return _m_error; }

  protected:
    std::string _m_error;
};

auto OpenSource(const ResolvedFile &file_) -> std::unique_ptr<ByteSource>;

}  // namespace sr
