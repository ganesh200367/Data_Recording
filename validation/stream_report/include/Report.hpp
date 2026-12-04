#pragma once
// Cross-file checks per stream (data vs missinglog vs recovery vs merge vs secondary source) and the report
// document the HTML page renders.

#include "Analyzer.hpp"
#include "Intervals.hpp"

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace sr {

struct MissingLog {
    bool        exists{false};
    std::string path;
    Ranges      ranges;  // normalized
    uint64_t    lines{0};
    uint64_t    bad_lines{0};
};

auto ReadMissingLog(const std::string &path_) -> MissingLog;

struct StreamInput {
    uint16_t   id{0};
    FileStats  data;
    FileStats  recovery;
    FileStats  merge;
    FileStats  secondary;
    bool       want_data{true};  // false in merge-only mode
    bool       want_recovery{true};
    bool       want_merge{true};
    bool       want_secondary{false};
    MissingLog log;
};

struct ReportMeta {
    std::string date;
    std::string derivative;
    std::string base_path;
    std::string recovery_path;
    std::string secondary_base_path;
    int         threads{0};
    double      elapsed_sec{0};
    int         market_close_sec{15 * 3600 + 30 * 60};
    int         consumption_after_sec{15 * 3600 + 30 * 60};  // merge's last record must be later than this
    uint32_t    expected_first_seq{1};
    int         cluster_min_streams{2};
    size_t      max_gap_rows{5000};
    bool        merge_only{false};  // only merge files were read; report merge metrics only
};

auto BuildReport(const ReportMeta &meta_, const std::vector<StreamInput> &streams_) -> nlohmann::json;

// Status of a stream in the report: "ok", "warn" or "fail".
auto StreamStatus(const nlohmann::json &stream_) -> std::string;

}  // namespace sr
