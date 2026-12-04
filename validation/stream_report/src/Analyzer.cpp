#include "Analyzer.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <sstream>

namespace sr {

namespace {

constexpr size_t kChunk = 8 << 20;

auto LatencyBucket(int64_t ns_) -> int {
    if (ns_ <= 1) return 0;
    const int b = static_cast<int>(std::log2(static_cast<double>(ns_)) * 4.0);
    return std::clamp(b, 0, kLatencyBuckets - 1);
}

// Days since 1970-01-01 -> civil date (Howard Hinnant's algorithm).
void CivilFromDays(int64_t z_, int &y_, unsigned &m_, unsigned &d_) {
    z_ += 719468;
    const int64_t  era = (z_ >= 0 ? z_ : z_ - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z_ - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp  = (5 * doy + 2) / 153;
    d_                 = doy - (153 * mp + 2) / 5 + 1;
    m_                 = mp < 10 ? mp + 3 : mp - 9;
    y_                 = static_cast<int>(yoe + era * 400 + (m_ <= 2 ? 1 : 0));
}

class Parser {
  public:
    Parser(FileStats &stats_, uint16_t expected_stream_, const AnalyzeOptions &options_)
        : _s(stats_), _expected_stream(expected_stream_), _opt(options_),
          _local_ts(HasLocalTimestamp(stats_.kind)), _entry(_local_ts ? kLocalTsSize + kHeaderSize : kHeaderSize) {}

    // Parses whole records in [data_, data_+size_). Returns bytes consumed; stops at an incomplete record.
    // Sets corrupt when a record has an impossible length (the rest of the file cannot be aligned).
    auto Parse(const char *data_, size_t size_, uint64_t base_offset_) -> size_t {
        size_t pos = 0;
        while (size_ - pos >= _entry) {
            uint64_t local = 0;
            if (_local_ts) std::memcpy(&local, data_ + pos, sizeof(local));
            NseHeader h{};
            std::memcpy(&h, data_ + pos + (_local_ts ? kLocalTsSize : 0), sizeof(h));
            if (h.msg_length < kHeaderSize || h.msg_length > kMaxMsgLength) {
                _s.corrupt        = true;
                _s.corrupt_offset = base_offset_ + pos;
                return pos;
            }
            const size_t total = (_local_ts ? kLocalTsSize : 0) + h.msg_length;
            if (size_ - pos < total) break;
            const char *body = data_ + pos + (_local_ts ? kLocalTsSize : 0) + kHeaderSize;
            Record(local, h, body, h.msg_length - kHeaderSize);
            pos += total;
        }
        return pos;
    }

    void Finish() {
        if (_run_open) PushRun();
    }

  private:
    void PushRun() {
        if (_s.present.size() < _opt.max_runs) {
            _s.present.emplace_back(_run_start, _run_end);
        } else {
            _s.present_capped = true;
        }
    }

    void Record(uint64_t local_, const NseHeader &h_, const char *body_, size_t body_len_) {
        ++_s.records;
        const unsigned char type = body_len_ > 0 ? static_cast<unsigned char>(body_[0]) : 0;
        ++_s.type_counts[type];
        const bool order = h_.msg_length == kOrderLength;
        const bool trade = h_.msg_length == kTradeLength;
        if (order) {
            ++_s.orders;
        } else if (trade) {
            ++_s.trades;
        } else {
            ++_s.other_length;
        }
        if (h_.stream_id != _expected_stream) ++_s.stream_mismatch;

        uint64_t exch = 0;
        if (body_len_ >= 9) std::memcpy(&exch, body_ + 1, sizeof(exch));

        const uint32_t seq       = h_.seq_no;
        uint64_t       missing   = 0;
        if (!_s.any) {
            _s.any            = true;
            _s.first_seq      = seq;
            _s.last_seq       = seq;
            _s.first_exch_ts  = exch;
            _s.first_local_ts = local_;
            _run_start = _run_end = seq;
            _run_open             = true;
        } else if (seq > _s.last_seq) {
            if (seq != _s.last_seq + 1) {
                const uint32_t start = _s.last_seq + 1;
                const uint32_t end   = seq - 1;
                missing              = static_cast<uint64_t>(end) - start + 1;
                ++_s.gap_count;
                _s.missing += missing;
                if (_s.gaps.size() < _opt.max_gaps) {
                    _s.gaps.push_back({start, end, exch});
                } else {
                    _s.gaps_capped = true;
                }
                PushRun();
                _run_start = seq;
            }
            _run_end    = seq;
            _s.last_seq = seq;
        } else if (seq == _s.last_seq) {
            ++_s.duplicates;
        } else {
            ++_s.out_of_order;
        }

        if (exch != 0) {
            if (_s.last_exch_ts != 0 && exch < _s.last_exch_ts) ++_s.ts_backward;
            _s.last_exch_ts = exch;
        }
        if (local_ != 0) _s.last_local_ts = local_;

        if (exch == 0) return;
        auto &m = _s.minutes[MinuteOfDay(exch)];
        ++m.msgs;
        if (order) ++m.orders;
        if (trade) ++m.trades;
        m.missing += missing;

        if (!_local_ts || local_ == 0) return;
        if (_s.kind == FileKind::Merge && local_ == exch) {  // merge writes the exchange time for recovered records
            ++_s.recovered_records;
            return;
        }
        const int64_t lat = static_cast<int64_t>(local_ - exch);
        auto         &L   = _s.latency;
        if (L.count == 0) {
            L.min = L.max = lat;
        } else {
            L.min = std::min(L.min, lat);
            L.max = std::max(L.max, lat);
        }
        ++L.count;
        if (lat < 0) {
            ++L.negative;
        } else {
            ++L.hist[LatencyBucket(lat)];
        }
        ++m.lat_count;
        m.lat_sum += static_cast<double>(lat);
        m.lat_max = (m.lat_count == 1) ? lat : std::max(m.lat_max, lat);
    }

    FileStats            &_s;
    uint16_t              _expected_stream;
    const AnalyzeOptions &_opt;
    bool                  _local_ts;
    size_t                _entry;
    uint32_t              _run_start{0};
    uint32_t              _run_end{0};
    bool                  _run_open{false};
};

}  // namespace

auto FormatTimeOfDay(uint64_t ns_) -> std::string {
    const uint64_t secs = ns_ / 1'000'000'000ULL;
    const uint64_t tod  = secs % 86400ULL;
    std::ostringstream o;
    o << std::setfill('0') << std::setw(2) << tod / 3600 << ':' << std::setw(2) << tod % 3600 / 60 << ':'
      << std::setw(2) << tod % 60 << '.' << std::setw(9) << ns_ % 1'000'000'000ULL;
    return o.str();
}

auto FormatDate(uint64_t ns_) -> std::string {
    const int64_t days = static_cast<int64_t>(ns_ / 1'000'000'000ULL / 86400ULL) + 3652;  // 1970 -> 1980
    int           y    = 0;
    unsigned      m    = 0;
    unsigned      d    = 0;
    CivilFromDays(days, y, m, d);
    std::ostringstream o;
    o << std::setfill('0') << std::setw(4) << y << std::setw(2) << m << std::setw(2) << d;
    return o.str();
}

auto LatencyBucketValue(int bucket_) -> double { return std::pow(2.0, (bucket_ + 0.5) / 4.0); }

auto LatencyPercentile(const LatencyStats &lat_, double p_) -> double {
    uint64_t positive = 0;
    for (auto c : lat_.hist) positive += c;
    if (positive == 0) return 0;
    const auto target = static_cast<uint64_t>(std::ceil(p_ * static_cast<double>(positive)));
    uint64_t   seen   = 0;
    for (int b = 0; b < kLatencyBuckets; ++b) {
        seen += lat_.hist[b];
        if (seen >= target && lat_.hist[b] > 0) return std::min(LatencyBucketValue(b), static_cast<double>(lat_.max));
    }
    return static_cast<double>(lat_.max);
}

auto AnalyzeFile(FileKind kind_, const std::string &bin_path_, uint16_t expected_stream_, const AnalyzeOptions &options_)
    -> FileStats {
    const auto t0 = std::chrono::steady_clock::now();
    FileStats  s;
    s.kind          = kind_;
    s.expected_path = bin_path_;
    auto resolved   = ResolveFile(bin_path_);
    if (!resolved) return s;
    s.exists = true;
    s.file   = *resolved;

    auto source = OpenSource(s.file);
    if (!source->Error().empty()) {
        s.error = source->Error();
        return s;
    }

    Parser            parser(s, expected_stream_, options_);
    std::vector<char> buf(kChunk);
    size_t            have   = 0;
    uint64_t          offset = 0;  // decoded offset of buf[0]
    while (true) {
        const size_t n = source->Read(buf.data() + have, buf.size() - have);
        have += n;
        s.decoded_bytes += n;
        const size_t used = parser.Parse(buf.data(), have, offset);
        if (s.corrupt) {
            std::ostringstream o;
            o << "impossible record length at decoded offset " << s.corrupt_offset << "; rest of file not read";
            s.error = o.str();
            break;
        }
        std::memmove(buf.data(), buf.data() + used, have - used);
        have -= used;
        offset += used;
        if (n == 0) {
            s.trailing_bytes = have;
            break;
        }
    }
    parser.Finish();
    if (!source->Error().empty() && s.error.empty()) s.error = source->Error();
    s.truncated = source->Truncated();
    s.seconds   = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return s;
}

}  // namespace sr
