#include "Report.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace sr {

using nlohmann::json;

namespace {

auto Hhmm(int minute_) -> std::string {
    std::ostringstream o;
    o << std::setfill('0') << std::setw(2) << minute_ / 60 << ':' << std::setw(2) << minute_ % 60;
    return o.str();
}

auto SecondsOfDay(uint64_t ns_) -> int { return static_cast<int>((ns_ / 1'000'000'000ULL) % 86400ULL); }
auto NsOfDay(uint64_t ns_) -> uint64_t { return ns_ % (86400ULL * 1'000'000'000ULL); }

// Fit-for-consumption verdict, from the merge file only: it starts at the expected first sequence, its last
// record is later than consumption_after, and it has no missing sequence numbers.
auto ConsumptionJson(const ReportMeta &meta_, const StreamInput &s_) -> json {
    const FileStats &m = s_.merge;
    json             reasons = json::array();
    json             c;
    const bool       usable = s_.want_merge && m.exists && m.any;
    if (!s_.want_merge) {
        reasons.push_back("Merge check is off (check_merge = false)");
    } else if (!m.exists) {
        reasons.push_back("No merge file");
    } else if (!m.any) {
        reasons.push_back("Merge file has no records");
    }
    const bool first_ok = usable && m.first_seq == meta_.expected_first_seq;
    const bool last_ok  = usable && NsOfDay(m.last_exch_ts) > static_cast<uint64_t>(meta_.consumption_after_sec) * 1'000'000'000ULL;
    const bool gaps_ok  = usable && m.missing == 0;
    if (usable) {
        if (!first_ok) {
            reasons.push_back("Merge starts at sequence " + std::to_string(m.first_seq) + ", not " +
                              std::to_string(meta_.expected_first_seq));
        }
        if (!last_ok) {
            reasons.push_back("Merge's last record is at " + FormatTimeOfDay(m.last_exch_ts) + ", not after " +
                              Hhmm(meta_.consumption_after_sec / 60));
        }
        if (!gaps_ok) reasons.push_back(std::to_string(m.missing) + " sequence numbers missing in the merge");
    }
    c["ready"]         = usable && first_ok && last_ok && gaps_ok;
    c["first_seq_ok"]  = first_ok;
    c["last_time_ok"]  = last_ok;
    c["no_missing_ok"] = gaps_ok;
    c["reasons"]       = reasons;
    return c;
}

// Count of numbers in [lo_, hi_] inside a normalized set, by binary search.
auto CountInFast(const Ranges &set_, uint32_t lo_, uint32_t hi_) -> uint64_t {
    auto     it = std::lower_bound(set_.begin(), set_.end(), lo_, [](const Range &r, uint32_t v) { return r.second < v; });
    uint64_t n  = 0;
    for (; it != set_.end() && it->first <= hi_; ++it) {
        const uint32_t a = std::max(it->first, lo_);
        const uint32_t b = std::min(it->second, hi_);
        if (a <= b) n += static_cast<uint64_t>(b) - a + 1;
    }
    return n;
}

auto GapRanges(const FileStats &f_) -> Ranges {
    Ranges r;
    r.reserve(f_.gaps.size());
    for (const auto &g : f_.gaps) r.emplace_back(g.start, g.end);
    return Normalize(std::move(r));
}

// Everything the recorder should have logged as missing: the head (started late) plus mid-session gaps.
auto MissingSet(const FileStats &f_, uint32_t expected_first_) -> Ranges {
    Ranges r = GapRanges(f_);
    if (f_.any && f_.first_seq > expected_first_) r.emplace_back(expected_first_, f_.first_seq - 1);
    return Normalize(std::move(r));
}

auto TypeCounts(const FileStats &f_) -> json {
    json t = json::object();
    for (int c = 0; c < 256; ++c) {
        if (f_.type_counts[c] == 0) continue;
        const std::string key = (c >= 33 && c < 127) ? std::string(1, static_cast<char>(c)) : ("0x" + std::to_string(c));
        t[key] = f_.type_counts[c];
    }
    return t;
}

auto LatencyJson(const LatencyStats &l_) -> json {
    json j;
    j["count"]    = l_.count;
    j["negative"] = l_.negative;
    j["min"]      = l_.min;
    j["max"]      = l_.max;
    j["p50"]      = LatencyPercentile(l_, 0.50);
    j["p90"]      = LatencyPercentile(l_, 0.90);
    j["p99"]      = LatencyPercentile(l_, 0.99);
    j["p999"]     = LatencyPercentile(l_, 0.999);
    json hist     = json::array();
    for (int b = 0; b < kLatencyBuckets; ++b) {
        if (l_.hist[b] != 0) hist.push_back({LatencyBucketValue(b), l_.hist[b]});
    }
    j["hist"] = hist;
    return j;
}

auto FileJson(const FileStats &f_) -> json {
    json j;
    j["kind"]          = ToString(f_.kind);
    j["expected_path"] = f_.expected_path;
    j["exists"]        = f_.exists;
    if (!f_.exists) return j;
    j["path"]            = f_.file.path;
    j["format"]          = ToString(f_.file.compression);
    j["size"]            = f_.file.size_on_disk;
    j["decoded"]         = f_.decoded_bytes;
    j["other_formats"]   = f_.file.other_formats;
    j["error"]           = f_.error;
    j["truncated"]       = f_.truncated;
    j["trailing_bytes"]  = f_.trailing_bytes;
    j["seconds"]         = f_.seconds;
    j["records"]         = f_.records;
    j["orders"]          = f_.orders;
    j["trades"]          = f_.trades;
    j["other_length"]    = f_.other_length;
    j["types"]           = TypeCounts(f_);
    j["stream_mismatch"] = f_.stream_mismatch;
    j["first_seq"]       = f_.first_seq;
    j["last_seq"]        = f_.last_seq;
    j["first_time"]      = f_.any ? FormatTimeOfDay(f_.first_exch_ts) : "";
    j["last_time"]       = f_.any ? FormatTimeOfDay(f_.last_exch_ts) : "";
    j["first_date"]      = (f_.any && f_.first_exch_ts != 0) ? FormatDate(f_.first_exch_ts) : "";
    j["first_local"]     = f_.first_local_ts != 0 ? FormatTimeOfDay(f_.first_local_ts) : "";
    j["last_local"]      = f_.last_local_ts != 0 ? FormatTimeOfDay(f_.last_local_ts) : "";
    j["gap_count"]       = f_.gap_count;
    j["missing"]         = f_.missing;
    j["gaps_capped"]     = f_.gaps_capped;
    j["runs"]            = f_.present.size();
    j["runs_capped"]     = f_.present_capped;
    j["duplicates"]      = f_.duplicates;
    j["out_of_order"]    = f_.out_of_order;
    j["ts_backward"]     = f_.ts_backward;
    j["recovered_records"] = f_.recovered_records;
    if (f_.kind != FileKind::Recovery) j["latency"] = LatencyJson(f_.latency);
    return j;
}

void AddCheck(json &checks_, const std::string &level_, const std::string &area_, const std::string &text_) {
    checks_.push_back({{"level", level_}, {"area", area_}, {"text", text_}});
}

auto Num(uint64_t v_) -> std::string {
    std::string s = std::to_string(v_);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), ",");
    return s;
}

void FileHealthChecks(json &checks_, const FileStats &f_, const std::string &area_, const std::string &fail_level_) {
    if (!f_.error.empty()) AddCheck(checks_, fail_level_, area_, "Read error: " + f_.error);
    if (f_.truncated) AddCheck(checks_, "warn", area_, "Compressed file is truncated at the end (writer stopped mid-frame)");
    if (f_.trailing_bytes > 0) {
        AddCheck(checks_, "warn", area_, Num(f_.trailing_bytes) + " bytes of an incomplete record at the end of the file");
    }
    if (!f_.file.other_formats.empty()) {
        AddCheck(checks_, "warn", area_, "Same file also exists in another format: " + f_.file.other_formats.front());
    }
    if (f_.stream_mismatch > 0) {
        AddCheck(checks_, "fail", area_, Num(f_.stream_mismatch) + " records carry a different stream id");
    }
    if (f_.duplicates > 0 || f_.out_of_order > 0) {
        AddCheck(checks_, "warn", area_,
                 Num(f_.duplicates) + " duplicate and " + Num(f_.out_of_order) + " out-of-order sequence numbers");
    }
    if (f_.ts_backward > 0) {
        AddCheck(checks_, "warn", area_, Num(f_.ts_backward) + " records with an exchange timestamp earlier than the previous");
    }
}

}  // namespace

auto ReadMissingLog(const std::string &path_) -> MissingLog {
    MissingLog log;
    log.path = path_;
    std::ifstream in(path_);
    if (!in.is_open()) return log;
    log.exists = true;
    std::string line;
    Ranges      r;
    while (std::getline(in, line)) {
        if (line.empty() || line == "\r") continue;
        ++log.lines;
        unsigned long long a = 0;
        unsigned long long b = 0;
        char               comma = 0;
        std::istringstream ss(line);
        if (!(ss >> a >> comma >> b) || comma != ',' || a > b || b > 0xFFFFFFFFULL) {
            ++log.bad_lines;
            continue;
        }
        r.emplace_back(static_cast<uint32_t>(a), static_cast<uint32_t>(b));
    }
    log.ranges = Normalize(std::move(r));
    return log;
}

auto StreamStatus(const json &stream_) -> std::string {
    std::string status = "ok";
    for (const auto &c : stream_["checks"]) {
        const auto level = c["level"].get<std::string>();
        if (level == "fail") return "fail";
        if (level == "warn") status = "warn";
    }
    return status;
}

auto BuildReport(const ReportMeta &meta_, const std::vector<StreamInput> &streams_) -> json {
    json report;

    // Minute window shown on the charts: first to last minute with traffic on any stream.
    int min_minute = kMinutesPerDay;
    int max_minute = -1;
    for (const auto &s : streams_) {
        const FileStats &f = s.data.exists ? s.data : s.merge;
        for (int m = 0; m < kMinutesPerDay; ++m) {
            if (f.minutes[m].msgs == 0) continue;
            min_minute = std::min(min_minute, m);
            max_minute = std::max(max_minute, m);
        }
    }
    if (max_minute < 0) {
        min_minute = 9 * 60;
        max_minute = 15 * 60 + 30;
    }

    json        streams_json = json::array();
    uint64_t    total_records = 0;
    uint64_t    total_decoded = 0;
    uint64_t    total_on_disk = 0;
    for (const auto &s : streams_) {
        json st;
        st["id"] = s.id;
        json checks = json::array();
        const FileStats &d = s.data;

        // ---- recorded data ----
        Ranges data_missing;
        if (!s.want_data) {
            // merge-only mode: the data file was not read
        } else if (!d.exists) {
            AddCheck(checks, "fail", "data", "Recorded data file not found: " + d.expected_path + "[.zst|.gz]");
        } else {
            FileHealthChecks(checks, d, "data", "fail");
            if (!d.any) {
                AddCheck(checks, "fail", "data", "Data file has no records");
            } else {
                data_missing = MissingSet(d, meta_.expected_first_seq);
                if (d.first_seq != meta_.expected_first_seq) {
                    AddCheck(checks, "warn", "data",
                             "Recording starts at sequence " + Num(d.first_seq) + " (sequences " +
                                 Num(meta_.expected_first_seq) + ".." + Num(d.first_seq - 1) + " not recorded)");
                }
                if (d.gap_count > 0) {
                    AddCheck(checks, "info", "data",
                             Num(d.gap_count) + " gaps, " + Num(d.missing) + " sequence numbers missing mid-session");
                }
                if (d.gaps_capped) AddCheck(checks, "info", "data", "Gap list capped; comparisons below are partial");
                if (SecondsOfDay(d.last_exch_ts) < meta_.market_close_sec) {
                    AddCheck(checks, "warn", "data", "Last record at " + FormatTimeOfDay(d.last_exch_ts) + ", before market close");
                }
                const std::string fd = d.first_exch_ts != 0 ? FormatDate(d.first_exch_ts) : "";
                if (!fd.empty() && fd != meta_.date) {
                    AddCheck(checks, "warn", "data", "First record is dated " + fd + ", folder is " + meta_.date);
                }
                if (d.latency.negative > 0) {
                    AddCheck(checks, "info", "latency",
                             Num(d.latency.negative) + " records with local timestamp before the exchange timestamp (clock offset)");
                }
            }
        }

        // ---- missing log vs data gaps ----
        json mlj;
        mlj["path"]   = s.log.path;
        mlj["exists"] = s.log.exists;
        Ranges log_in_data;
        if (s.log.exists) {
            mlj["lines"]     = s.log.lines;
            mlj["bad_lines"] = s.log.bad_lines;
            mlj["ranges"]    = s.log.ranges.size();
            mlj["missing"]   = Total(s.log.ranges);
            if (d.any) {
                const Ranges beyond     = Intersect(s.log.ranges, Ranges{{d.last_seq + 1, 0xFFFFFFFFU}});
                const Ranges in_log     = Subtract(s.log.ranges, beyond);
                const Ranges not_in_log = Subtract(data_missing, s.log.ranges);
                const Ranges not_in_data = Subtract(in_log, data_missing);
                mlj["after_last_seq"]     = Total(beyond);
                mlj["in_data_not_in_log"] = Total(not_in_log);
                mlj["in_log_not_in_data"] = Total(not_in_data);
                if (Total(not_in_log) > 0) {
                    AddCheck(checks, "warn", "missinglog",
                             Num(Total(not_in_log)) + " missing sequence numbers are not listed in the missing log");
                }
                if (Total(not_in_data) > 0) {
                    AddCheck(checks, "warn", "missinglog",
                             Num(Total(not_in_data)) + " sequence numbers listed as missing are present in the data file");
                }
                if (Total(beyond) > 0) {
                    AddCheck(checks, "info", "missinglog",
                             Num(Total(beyond)) + " sequence numbers logged after the last recorded one (dropped at shutdown)");
                }
            }
            if (s.log.bad_lines > 0) AddCheck(checks, "warn", "missinglog", Num(s.log.bad_lines) + " unreadable lines");
        } else if (!data_missing.empty()) {
            AddCheck(checks, "warn", "missinglog", "Missing log not found but the data file has gaps");
        }
        st["missinglog"] = mlj;

        // ---- recovery coverage ----
        Ranges recovered_set;
        json   rcj = json::object();
        if (s.want_recovery) {
            const FileStats &r = s.recovery;
            if (r.exists) {
                FileHealthChecks(checks, r, "recovery", "warn");
                recovered_set = Normalize(r.present);
            }
            const Ranges recovered = Intersect(data_missing, recovered_set);
            const Ranges still     = Subtract(data_missing, recovered_set);
            rcj["needed"]          = Total(data_missing);
            rcj["recovered"]       = Total(recovered);
            rcj["still_missing"]   = Total(still);
            rcj["extra"]           = Total(Subtract(recovered_set, data_missing));  // recovered but never missing
            if (!data_missing.empty()) {
                if (!r.exists) {
                    AddCheck(checks, "warn", "recovery", "No recovery file; " + Num(Total(data_missing)) + " sequence numbers missing");
                } else if (!still.empty()) {
                    AddCheck(checks, "warn", "recovery",
                             Num(Total(still)) + " of " + Num(Total(data_missing)) + " missing sequence numbers not recovered");
                }
            }
            if (r.present_capped) AddCheck(checks, "info", "recovery", "Recovery run list capped; coverage is partial");
        }
        st["recovery_cov"] = rcj;

        // ---- merge ----
        if (s.want_merge) {
            const FileStats &m = s.merge;
            if (!m.exists) {
                AddCheck(checks, s.want_data ? "info" : "fail", "merge", "No merge file (yet)");
            } else {
                FileHealthChecks(checks, m, "merge", "fail");
                if (!m.any) {
                    AddCheck(checks, "fail", "merge", "Merge file has no records");
                } else {
                    if (m.first_seq != meta_.expected_first_seq) {
                        AddCheck(checks, "fail", "merge", "Merge starts at sequence " + Num(m.first_seq));
                    }
                    if (m.gap_count > 0) {
                        AddCheck(checks, "fail", "merge",
                                 Num(m.gap_count) + " gaps, " + Num(m.missing) + " sequence numbers missing in the merge");
                    }
                    if (SecondsOfDay(m.last_exch_ts) < meta_.market_close_sec) {
                        AddCheck(checks, "fail", "merge", "Merge ends at " + FormatTimeOfDay(m.last_exch_ts) + ", before market close");
                    }
                    if (d.any && m.last_seq < d.last_seq) {
                        AddCheck(checks, "fail", "merge",
                                 "Merge ends at sequence " + Num(m.last_seq) + ", data goes to " + Num(d.last_seq));
                    }
                }
            }
        }

        // ---- secondary source ----
        json   cmp = json::object();
        Ranges sec_gaps;
        const bool sec_compared = s.want_secondary && d.any && s.secondary.exists && s.secondary.any;
        if (s.want_secondary) {
            const FileStats &sec = s.secondary;
            cmp["available"] = sec.exists && sec.any;
            if (!sec.exists) {
                AddCheck(checks, "info", "secondary", "No secondary-source data file");
            } else {
                FileHealthChecks(checks, sec, "secondary", "warn");
            }
            if (d.any && sec.exists && sec.any) {
                const uint32_t lo     = std::max(d.first_seq, sec.first_seq);
                const uint32_t hi     = std::min(d.last_seq, sec.last_seq);
                const Ranges   window = lo <= hi ? Ranges{{lo, hi}} : Ranges{};
                const Ranges   p      = Intersect(GapRanges(d), window);
                sec_gaps              = Intersect(GapRanges(sec), window);
                const Ranges common   = Intersect(p, sec_gaps);
                cmp["window_first"]   = lo;
                cmp["window_last"]    = hi;
                cmp["primary_missing"]   = Total(p);
                cmp["secondary_missing"] = Total(sec_gaps);
                cmp["common"]            = Total(common);
                cmp["only_primary"]      = Total(Subtract(p, sec_gaps));
                cmp["only_secondary"]    = Total(Subtract(sec_gaps, p));
                if (!common.empty()) {
                    AddCheck(checks, "info", "secondary",
                             Num(Total(common)) + " sequence numbers missing on both sources (exchange side / upstream)");
                }
            }
        }
        st["compare"] = cmp;

        // ---- gap table (data file; merge file in merge-only mode) ----
        const FileStats &gsrc = s.want_data ? d : s.merge;
        json gaps = json::array();
        for (size_t i = 0; i < gsrc.gaps.size() && i < meta_.max_gap_rows; ++i) {
            const Gap &g = gsrc.gaps[i];
            gaps.push_back({g.start, g.end, g.ts_after != 0 ? FormatTimeOfDay(g.ts_after) : "",
                            s.log.exists ? static_cast<int64_t>(CountInFast(s.log.ranges, g.start, g.end)) : -1,
                            s.want_recovery ? static_cast<int64_t>(CountInFast(recovered_set, g.start, g.end)) : -1,
                            sec_compared ? static_cast<int64_t>(CountInFast(sec_gaps, g.start, g.end)) : -1});
        }
        st["gaps"]       = gaps;
        st["gap_rows_capped"] = gsrc.gaps.size() > meta_.max_gap_rows || gsrc.gaps_capped;
        if (d.any && d.first_seq > meta_.expected_first_seq) {
            st["head_gap"] = {meta_.expected_first_seq, d.first_seq - 1,
                              s.want_recovery ? static_cast<int64_t>(CountInFast(recovered_set, meta_.expected_first_seq,
                                                                                 d.first_seq - 1))
                                              : -1};
        }

        // ---- per-minute series (data file, else merge) ----
        const FileStats &src = d.exists ? d : s.merge;
        json mins;
        for (const char *k : {"msgs", "orders", "trades", "missing", "lat_max", "lat_mean"}) mins[k] = json::array();
        for (int m = min_minute; m <= max_minute; ++m) {
            const auto &ms = src.minutes[m];
            mins["msgs"].push_back(ms.msgs);
            mins["orders"].push_back(ms.orders);
            mins["trades"].push_back(ms.trades);
            mins["missing"].push_back(ms.missing);
            mins["lat_max"].push_back(ms.lat_max);
            mins["lat_mean"].push_back(ms.lat_count ? std::llround(ms.lat_sum / static_cast<double>(ms.lat_count)) : 0);
        }
        st["minutes"] = mins;

        st["files"] = json::object();
        if (s.want_data) st["files"]["data"] = FileJson(d);
        if (s.want_recovery) st["files"]["recovery"] = FileJson(s.recovery);
        if (s.want_merge) st["files"]["merge"] = FileJson(s.merge);
        if (s.want_secondary) st["files"]["secondary"] = FileJson(s.secondary);
        st["checks"] = checks;
        st["status"] = StreamStatus(st);
        st["consumption"] = ConsumptionJson(meta_, s);

        for (const FileStats *f : {&s.data, &s.recovery, &s.merge, &s.secondary}) {
            total_decoded += f->decoded_bytes;
            total_on_disk += f->exists ? f->file.size_on_disk : 0;
        }
        total_records += s.want_data ? d.records : s.merge.records;
        streams_json.push_back(std::move(st));
    }

    // Minutes where many streams lost packets together: points to a shared cause (NIC, switch, exchange).
    json clusters = json::array();
    for (int m = min_minute; m <= max_minute; ++m) {
        json     ids   = json::array();
        uint64_t total = 0;
        for (const auto &s : streams_) {
            const uint64_t miss = (meta_.merge_only ? s.merge : s.data).minutes[m].missing;
            if (miss == 0) continue;
            ids.push_back(s.id);
            total += miss;
        }
        if (static_cast<int>(ids.size()) >= meta_.cluster_min_streams) {
            clusters.push_back({{"minute", Hhmm(m)}, {"streams", ids}, {"missing", total}});
        }
    }

    const auto now  = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm    tm{};
    localtime_r(&now, &tm);
    std::ostringstream gen;
    gen << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");

    report["meta"] = {{"date", meta_.date},
                      {"derivative", meta_.derivative},
                      {"generated_at", gen.str()},
                      {"base_path", meta_.base_path},
                      {"recovery_path", meta_.recovery_path},
                      {"secondary_base_path", meta_.secondary_base_path},
                      {"threads", meta_.threads},
                      {"elapsed_sec", meta_.elapsed_sec},
                      {"decoded_bytes", total_decoded},
                      {"bytes_on_disk", total_on_disk},
                      {"total_records", total_records},
                      {"market_close", Hhmm(meta_.market_close_sec / 60)},
                      {"consumption_after", Hhmm(meta_.consumption_after_sec / 60)},
                      {"expected_first_seq", meta_.expected_first_seq},
                      {"cluster_min_streams", meta_.cluster_min_streams},
                      {"merge_only", meta_.merge_only},
                      {"minute_start", min_minute},
                      {"minute_end", max_minute}};
    report["streams"]  = streams_json;
    report["clusters"] = clusters;
    return report;
}

}  // namespace sr
