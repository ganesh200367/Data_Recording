#pragma once
// One pass over one recorded file: sequence continuity, message counts, timestamps, latency, per-minute
// activity. Files are read in large chunks and parsed in place.

#include "Intervals.hpp"
#include "Records.hpp"
#include "Reader.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sr {

constexpr int kMinutesPerDay   = 1440;
constexpr int kLatencyBuckets  = 256;  // log scale, 4 buckets per power of two of nanoseconds

struct MinuteStats {
    uint64_t msgs{0};
    uint64_t orders{0};
    uint64_t trades{0};
    uint64_t missing{0};    // sequence numbers missing just before packets of this minute
    uint64_t lat_count{0};
    double   lat_sum{0};    // ns
    int64_t  lat_max{0};    // ns
};

struct Gap {
    uint32_t start;
    uint32_t end;       // inclusive
    uint64_t ts_after;  // exchange timestamp of the first packet after the gap (0 = unknown)
};

struct LatencyStats {
    uint64_t                                count{0};
    uint64_t                                negative{0};  // local timestamp earlier than the exchange's
    int64_t                                 min{0};
    int64_t                                 max{0};
    std::array<uint64_t, kLatencyBuckets>   hist{};
};

struct FileStats {
    FileKind    kind{FileKind::Data};
    std::string expected_path;  // the .bin path asked for
    bool        exists{false};
    ResolvedFile file;

    std::string error;          // open / decode error, or corrupt record
    bool        truncated{false};
    uint64_t    trailing_bytes{0};  // bytes of an incomplete record at the end
    uint64_t    corrupt_offset{0};  // decoded offset of a record with an impossible length
    bool        corrupt{false};
    uint64_t    decoded_bytes{0};
    double      seconds{0};

    uint64_t                     records{0};
    uint64_t                     orders{0};
    uint64_t                     trades{0};
    uint64_t                     other_length{0};
    std::array<uint64_t, 256>    type_counts{};
    uint64_t                     stream_mismatch{0};

    bool     any{false};
    uint32_t first_seq{0};
    uint32_t last_seq{0};      // highest sequence seen
    uint64_t first_exch_ts{0};
    uint64_t last_exch_ts{0};
    uint64_t first_local_ts{0};
    uint64_t last_local_ts{0};

    uint64_t         gap_count{0};
    uint64_t         missing{0};      // sequence numbers inside [first_seq, last_seq] never seen
    std::vector<Gap> gaps;            // capped at max_gaps
    bool             gaps_capped{false};
    Ranges           present;         // contiguous runs of seen sequences, capped at max_runs
    bool             present_capped{false};
    uint64_t         duplicates{0};
    uint64_t         out_of_order{0};
    uint64_t         ts_backward{0};  // exchange timestamp lower than the previous record's
    uint64_t         recovered_records{0};  // merge: records filled from recovery (local ts == exchange ts)

    std::array<MinuteStats, kMinutesPerDay> minutes{};
    LatencyStats                            latency;
};

struct AnalyzeOptions {
    size_t max_gaps{20000};
    size_t max_runs{200000};
};

auto AnalyzeFile(FileKind kind_, const std::string &bin_path_, uint16_t expected_stream_, const AnalyzeOptions &options_)
    -> FileStats;

// Approximate latency percentile (0..1) from the histogram, in ns.
auto LatencyPercentile(const LatencyStats &lat_, double p_) -> double;
// Representative value of a histogram bucket, in ns.
auto LatencyBucketValue(int bucket_) -> double;

}  // namespace sr
