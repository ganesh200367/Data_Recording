// stream_report: validates stream-wise recorded NSE TBT data and writes an interactive HTML report.
//
//   stream_report <config.json> [--date YYYYMMDD] [--stream N] [--threads N]
//
// Every file (data, recovery, merge, secondary source) of every stream is read by a pool of worker threads,
// so a day's files are decoded in parallel. Plain, .zst and .gz files are detected automatically.

#include "Analyzer.hpp"
#include "Report.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

extern const char *const kReportTemplate;  // web/report.html, embedded at build time

namespace {

using nlohmann::json;
namespace fs = std::filesystem;

struct Config {
    std::string           derivative{"FO"};
    std::vector<uint16_t> streams;
    std::string           start_date;
    std::string           end_date;
    std::string           base_path;
    std::string           recovery_path;
    std::string           secondary_base_path;  // empty = no source comparison
    std::string           output_path{"."};
    bool                  check_recovery{true};
    bool                  check_merge{true};
    bool                  merge_only{false};  // read and report the merge files only
    int                   threads{0};
    int                   market_close_sec{15 * 3600 + 30 * 60};
    int                   consumption_after_sec{15 * 3600 + 30 * 60};  // merge must end after this to be consumable
    uint32_t              expected_first_seq{1};
    int                   cluster_min_streams{0};  // 0 = half the streams, at least 2
    size_t                max_gap_rows{5000};
    sr::AnalyzeOptions    analyze;
};

auto ParseHhmm(const std::string &s_) -> int {
    const auto colon = s_.find(':');
    if (colon == std::string::npos) throw std::runtime_error("time must be HH:MM, got " + s_);
    return std::stoi(s_.substr(0, colon)) * 3600 + std::stoi(s_.substr(colon + 1)) * 60;
}

auto TrimSlash(std::string p_) -> std::string {
    while (p_.size() > 1 && p_.back() == '/') p_.pop_back();
    return p_;
}

auto LoadConfig(const std::string &path_) -> Config {
    std::ifstream in(path_);
    if (!in.is_open()) throw std::runtime_error("cannot open config " + path_);
    const json j = json::parse(in, nullptr, true, true);  // allow comments
    Config     c;
    c.derivative = j.value("derivative", c.derivative);
    if (j.contains("streams") && j["streams"].is_array() && !j["streams"].empty()) {
        c.streams = j["streams"].get<std::vector<uint16_t>>();
    } else {
        const int n = j.value("num_stream", c.derivative == "CM" ? 5 : 18);
        for (int i = 1; i <= n; ++i) c.streams.push_back(static_cast<uint16_t>(i));
    }
    c.start_date          = j.at("start_date").get<std::string>();
    c.end_date            = j.value("end_date", c.start_date);
    c.base_path           = TrimSlash(j.at("base_path").get<std::string>());
    c.recovery_path       = TrimSlash(j.value("recovery_path", c.base_path));
    c.secondary_base_path = TrimSlash(j.value("secondary_base_path", std::string()));
    c.output_path         = TrimSlash(j.value("output_path", c.output_path));
    c.check_recovery      = j.value("check_recovery", true);
    c.check_merge         = j.value("check_merge", true);
    c.merge_only          = j.value("merge_only", false);
    c.threads             = j.value("threads", 0);
    c.market_close_sec    = ParseHhmm(j.value("market_close", std::string("15:30")));
    c.consumption_after_sec = ParseHhmm(j.value("consumption_after", std::string("15:30")));
    c.expected_first_seq  = j.value("expected_first_seq", 1U);
    c.cluster_min_streams = j.value("cluster_min_streams", 0);
    c.max_gap_rows        = j.value("max_gap_rows", c.max_gap_rows);
    c.analyze.max_gaps    = j.value("max_gaps", c.analyze.max_gaps);
    c.analyze.max_runs    = j.value("max_runs", c.analyze.max_runs);
    return c;
}

// Next calendar day of a YYYYMMDD string (no time zone involved).
auto NextDate(const std::string &d_) -> std::string {
    int       y      = std::stoi(d_.substr(0, 4));
    int       m      = std::stoi(d_.substr(4, 2));
    int       d      = std::stoi(d_.substr(6, 2));
    const int dim[]  = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap  = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    const int  days  = (m == 2 && leap) ? 29 : dim[m - 1];
    if (++d > days) {
        d = 1;
        if (++m > 12) {
            m = 1;
            ++y;
        }
    }
    std::ostringstream o;
    o << std::setfill('0') << std::setw(4) << y << std::setw(2) << m << std::setw(2) << d;
    return o.str();
}

struct Job {
    sr::FileKind   kind;
    std::string    path;
    uint16_t       stream;
    sr::FileStats *out;
};

void RunJobs(std::vector<Job> &jobs_, int threads_, const sr::AnalyzeOptions &options_) {
    std::atomic<size_t> next{0};
    std::atomic<size_t> done{0};
    std::mutex          print_mutex;
    const bool          tty = isatty(STDERR_FILENO) != 0;
    auto                worker = [&]() {
        while (true) {
            const size_t i = next.fetch_add(1);
            if (i >= jobs_.size()) return;
            Job &job  = jobs_[i];
            *job.out  = sr::AnalyzeFile(job.kind, job.path, job.stream, options_);
            const size_t n = done.fetch_add(1) + 1;
            std::lock_guard<std::mutex> lock(print_mutex);
            std::cerr << (tty ? "\r" : "") << "  [" << n << "/" << jobs_.size() << "] " << std::left << std::setw(9)
                      << sr::ToString(job.kind) << " stream " << std::setw(3) << job.stream << std::right;
            if (job.out->exists) {
                std::cerr << std::fixed << std::setprecision(2) << " " << job.out->seconds << " s";
            } else {
                std::cerr << " not found";
            }
            std::cerr << (tty ? "            " : "\n") << std::flush;
        }
    };
    std::vector<std::thread> pool;
    const int n = std::max(1, std::min<int>(threads_, static_cast<int>(jobs_.size())));
    pool.reserve(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) pool.emplace_back(worker);
    for (auto &t : pool) t.join();
    if (tty) std::cerr << "\n";
}

auto ProcessDate(const Config &c_, const std::string &date_, int threads_) -> int {
    const auto t0 = std::chrono::steady_clock::now();
    const std::string dt = c_.derivative;

    std::vector<sr::StreamInput> streams(c_.streams.size());
    std::vector<Job>             jobs;
    for (size_t i = 0; i < c_.streams.size(); ++i) {
        auto          &s   = streams[i];
        const uint16_t id  = c_.streams[i];
        const auto     sid = std::to_string(id);
        s.id               = id;
        s.want_data        = !c_.merge_only;
        s.want_recovery    = c_.check_recovery && !c_.merge_only;
        s.want_merge       = c_.check_merge || c_.merge_only;
        s.want_secondary   = !c_.secondary_base_path.empty() && !c_.merge_only;
        if (s.want_data) {
            jobs.push_back({sr::FileKind::Data, c_.base_path + "/" + date_ + "/data/" + dt + "_" + sid + "_data.bin", id, &s.data});
        }
        if (s.want_recovery) {
            jobs.push_back({sr::FileKind::Recovery,
                            c_.recovery_path + "/" + date_ + "/recovery/" + dt + "_recovery_" + sid + ".bin", id, &s.recovery});
        }
        if (s.want_merge) {
            jobs.push_back({sr::FileKind::Merge, c_.base_path + "/" + date_ + "/merge/" + dt + "_merge_" + sid + ".bin", id, &s.merge});
        }
        if (s.want_secondary) {
            jobs.push_back({sr::FileKind::Secondary,
                            c_.secondary_base_path + "/" + date_ + "/data/" + dt + "_" + sid + "_data.bin", id, &s.secondary});
        }
        if (s.want_data) s.log = sr::ReadMissingLog(c_.base_path + "/" + date_ + "/missinglog/" + dt + "_" + sid + ".csv");
    }
    // Biggest work first is unknown before reading; data files are the largest, so they go first.
    std::stable_sort(jobs.begin(), jobs.end(), [](const Job &a, const Job &b) {
        return (a.kind == sr::FileKind::Data || a.kind == sr::FileKind::Merge) &&
               !(b.kind == sr::FileKind::Data || b.kind == sr::FileKind::Merge);
    });

    std::cerr << date_ << " " << dt << (c_.merge_only ? " (merge only)" : "") << ": " << jobs.size() << " files, " << std::min<size_t>(threads_, jobs.size())
              << " threads\n";
    RunJobs(jobs, threads_, c_.analyze);

    sr::ReportMeta meta;
    meta.date                = date_;
    meta.derivative          = dt;
    meta.base_path           = c_.base_path;
    meta.recovery_path       = c_.recovery_path;
    meta.secondary_base_path = c_.secondary_base_path;
    meta.threads             = threads_;
    meta.market_close_sec    = c_.market_close_sec;
    meta.consumption_after_sec = c_.consumption_after_sec;
    meta.expected_first_seq  = c_.expected_first_seq;
    meta.cluster_min_streams = c_.cluster_min_streams > 0
                                   ? c_.cluster_min_streams
                                   : std::max(2, static_cast<int>((c_.streams.size() + 1) / 2));
    meta.max_gap_rows        = c_.max_gap_rows;
    meta.merge_only          = c_.merge_only;
    meta.elapsed_sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    const json report = sr::BuildReport(meta, streams);

    std::error_code ec;
    fs::create_directories(c_.output_path, ec);
    const std::string stem      = c_.output_path + "/stream_report_" + date_ + "_" + dt;
    std::string       json_text = report.dump();
    {
        std::ofstream out(stem + ".json");
        out << json_text;
    }
    // Inside <script>, "</" must not appear literally.
    for (size_t p = json_text.find("</"); p != std::string::npos; p = json_text.find("</", p + 3)) {
        json_text.replace(p, 2, "<\\/");
    }
    std::string       html        = kReportTemplate;
    const std::string placeholder = "__REPORT_JSON__";
    const auto        at          = html.find(placeholder);
    if (at == std::string::npos) throw std::runtime_error("report template has no " + placeholder);
    html.replace(at, placeholder.size(), json_text);
    {
        std::ofstream out(stem + ".html");
        out << html;
        if (!out) throw std::runtime_error("could not write " + stem + ".html");
    }

    int fails = 0;
    std::cout << "\n" << date_ << " " << dt << "\n";
    for (const auto &st : report["streams"]) {
        const auto status = st["status"].get<std::string>();
        if (status == "fail") ++fails;
        const auto &cons = st["consumption"];
        std::cout << "  stream " << std::setw(3) << st["id"].get<int>() << "  " << (status == "ok" ? "OK  " : status == "warn" ? "WARN" : "FAIL")
                  << "  " << (cons["ready"].get<bool>() ? "READY FOR CONSUMPTION" : "NOT READY FOR CONSUMPTION");
        for (const auto &why : cons["reasons"]) std::cout << "\n      * [consumption] " << why.get<std::string>();
        for (const auto &chk : st["checks"]) {
            const auto level = chk["level"].get<std::string>();
            if (level == "fail" || level == "warn") {
                std::cout << "\n      - [" << chk["area"].get<std::string>() << "] " << chk["text"].get<std::string>();
            }
        }
        std::cout << "\n";
    }
    std::cout << "  report: " << stem << ".html (" << std::fixed << std::setprecision(1) << meta.elapsed_sec << " s)\n";
    return fails;
}

void PrintUsage(const char *argv0_) {
    std::cerr << "Usage: " << argv0_ << " <config.json> [--date YYYYMMDD] [--stream N]... [--threads N] [--merge-only]\n"
              << "  --date        validate this day only (overrides start_date / end_date)\n"
              << "  --stream      validate only these streams (repeatable)\n"
              << "  --threads     worker threads reading files in parallel (default: config, else all cores)\n"
              << "  --merge-only  read and report the merge files only (same as \"merge_only\": true)\n"
              << "Exit code: 0 all streams OK/WARN, 1 at least one FAIL, 2 usage or config error.\n";
}

}  // namespace

auto main(int argc, char *argv[]) -> int {
    std::string           config_path;
    std::optional<std::string> date;
    std::vector<uint16_t> only_streams;
    int                   threads = 0;
    bool                  merge_only = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--merge-only") {
            merge_only = true;
        } else if (a == "--date" && i + 1 < argc) {
            date = argv[++i];
        } else if (a == "--stream" && i + 1 < argc) {
            only_streams.push_back(static_cast<uint16_t>(std::stoi(argv[++i])));
        } else if (a == "--threads" && i + 1 < argc) {
            threads = std::stoi(argv[++i]);
        } else if (a == "-h" || a == "--help") {
            PrintUsage(argv[0]);
            return 0;
        } else if (config_path.empty() && !a.empty() && a[0] != '-') {
            config_path = a;
        } else {
            std::cerr << "Unknown argument '" << a << "'\n";
            PrintUsage(argv[0]);
            return 2;
        }
    }
    if (config_path.empty()) {
        PrintUsage(argv[0]);
        return 2;
    }

    Config config;
    try {
        config = LoadConfig(config_path);
    } catch (const std::exception &ex) {
        std::cerr << "[ERROR] config: " << ex.what() << "\n";
        return 2;
    }
    if (date) config.start_date = config.end_date = *date;
    if (!only_streams.empty()) config.streams = only_streams;
    if (merge_only) config.merge_only = true;
    if (threads <= 0) threads = config.threads;
    if (threads <= 0) threads = static_cast<int>(std::max(1U, std::thread::hardware_concurrency()));

    int total_fails = 0;
    try {
        for (std::string d = config.start_date; d <= config.end_date; d = NextDate(d)) {
            if (!fs::exists(config.base_path + "/" + d)) {
                std::cerr << d << ": no folder " << config.base_path << "/" << d << ", skipped\n";
                continue;
            }
            total_fails += ProcessDate(config, d, threads);
        }
    } catch (const std::exception &ex) {
        std::cerr << "[ERROR] " << ex.what() << "\n";
        return 2;
    }
    return total_fails > 0 ? 1 : 0;
}
