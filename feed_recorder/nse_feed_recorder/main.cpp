#include <pthread.h>
#include <sched.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <thread>
#include <vector>

#include "FileWriter.hpp"
#include "NSE_FeedRecorderSettings.hpp"
#include "StreamStats.hpp"
#include "Timestamping.hpp"
#include "UDPReceiver.hpp"

using JsonT = nlohmann::json;

namespace {

std::atomic<bool> g_stop{false};

extern "C" void OnSignal(int /*sig*/) { g_stop.store(true); }

auto Trim(std::string value_) -> std::string {
    const auto *ws = " \t\r\n";
    value_.erase(0, value_.find_first_not_of(ws));
    value_.erase(value_.find_last_not_of(ws) + 1);
    return value_;
}

auto TodayString() -> std::string {
    std::time_t now = std::time(nullptr);
    std::tm     local{};
    localtime_r(&now, &local);
    std::ostringstream out;
    out << std::put_time(&local, "%Y%m%d");
    return out.str();
}

struct Stream {
    NSE_Configurations           config;
    std::unique_ptr<StreamStats> stats;
    std::unique_ptr<FileWriter>  writer;
    std::unique_ptr<UDPReceiver> receiver;
};

void RunStream(Stream &stream_) {
    const auto &cfg = stream_.config;
    if (cfg._coreAffinity >= 0) {
        cpu_set_t cpuset;
        CPU_ZERO(&cpuset);
        CPU_SET(cfg._coreAffinity, &cpuset);
        if (pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset) != 0) {
            std::cerr << "[WARN] " << cfg._derivativeType << "_" << cfg._streamId << ": could not pin to core "
                      << cfg._coreAffinity << std::endl;
        }
    }
    stream_.stats->running.store(true);
    try {
        stream_.receiver->Run(g_stop);
    } catch (const std::exception &ex) {
        std::cerr << "[ERROR] " << cfg._derivativeType << "_" << cfg._streamId << " stopped: " << ex.what() << std::endl;
    }
    stream_.stats->running.store(false);
}

void PrintStats(const std::vector<Stream> &streams_, double interval_sec_, std::map<const Stream *, uint64_t> &prev_) {
    std::ostringstream out;
    out << "---- " << TodayString() << " stats ----\n";
    for (const auto &s : streams_) {
        const auto &st      = *s.stats;
        const auto  packets = st.packets_written.load(std::memory_order_relaxed);
        const auto  rate    = static_cast<double>(packets - prev_[&s]) / interval_sec_;
        prev_[&s]           = packets;
        out << std::left << std::setw(6) << (s.config._derivativeType + "_" + std::to_string(s.config._streamId))
            << (st.running.load() ? "" : " STOPPED") << " seq=" << st.last_sequence.load(std::memory_order_relaxed)
            << " pkts=" << packets << " (" << static_cast<uint64_t>(rate) << "/s)"
            << " gaps=" << st.gap_events.load(std::memory_order_relaxed)
            << " missing=" << st.missing_sequences.load(std::memory_order_relaxed)
            << " kernel_drops=" << st.kernel_drops.load(std::memory_order_relaxed)
            << " dup=" << st.duplicates.load(std::memory_order_relaxed)
            << " bad=" << st.bad_packets.load(std::memory_order_relaxed)
            << " hw_ts=" << st.hw_timestamps.load(std::memory_order_relaxed)
            << " fallback_ts=" << st.fallback_timestamps.load(std::memory_order_relaxed)
            << " write_err=" << st.write_errors.load(std::memory_order_relaxed) << '\n';
    }
    std::cout << out.str() << std::flush;
}

}  // namespace

auto main(int argc, char *argv[]) -> int {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <config.json>" << std::endl;
        return 1;
    }

    std::vector<Stream> streams;
    std::string         dateFolder;
    ReceiverOptions     options;
    size_t              writeBufferBytes = 1 << 20;
    int64_t             flushIntervalNs  = 1'000'000;  // 1 ms
    int                 statsIntervalSec = 30;

    try {
        std::ifstream file(argv[1]);
        if (!file.is_open()) throw std::runtime_error(std::string("could not open config file ") + argv[1]);
        JsonT config = JsonT::parse(file);

        const std::string baseFolder = Trim(config.at("base_path").get<std::string>());
        options.timestamp_source = ParseTimestampSource(config.value("timestamp_source", std::string("hardware")));
        options.hw_timestamp_offset_ns = config.value("hw_timestamp_offset_ns", int64_t{0});
        options.socket_rcvbuf_bytes    = config.value("socket_rcvbuf_bytes", 64 << 20);
        options.busy_poll              = config.value("busy_poll", true);
        writeBufferBytes               = config.value("write_buffer_bytes", size_t{1} << 20);
        flushIntervalNs                = config.value("flush_interval_us", int64_t{1000}) * 1000;
        statsIntervalSec               = config.value("stats_interval_sec", 30);
        if (writeBufferBytes < 4096) throw std::runtime_error("write_buffer_bytes must be >= 4096");
        if (statsIntervalSec < 1) throw std::runtime_error("stats_interval_sec must be >= 1");

        dateFolder = baseFolder + "/" + TodayString();
        std::filesystem::create_directories(dateFolder);

        std::cout << "Config            : " << argv[1] << "\n"
                  << "Output folder     : " << dateFolder << "\n"
                  << "Timestamp source  : " << ToString(options.timestamp_source) << "\n";

        std::set<std::pair<std::string, uint16_t>> seenIds;
        std::set<std::string>                      interfaces;
        for (const auto &setting : config.at("NSE_Feed_Recorder_Settings")) {
            Stream stream;
            auto  &cfg                  = stream.config;
            cfg._derivativeType        = Trim(setting.at("DerivativeType").get<std::string>());
            cfg._iPAddress             = Trim(setting.at("secondary_ip").get<std::string>());
            cfg._secondaryEthInterface = Trim(setting.at("interface").get<std::string>());
            cfg._secondaryPort         = setting.at("secondary_port").get<uint16_t>();
            cfg._streamId              = setting.at("stream_id").get<uint16_t>();
            cfg._coreAffinity          = setting.value("core_affinity", -1);
            if (!seenIds.insert({cfg._derivativeType, cfg._streamId}).second) {
                throw std::runtime_error("duplicate stream " + cfg._derivativeType + "_" +
                                         std::to_string(cfg._streamId) + " in config");
            }
            interfaces.insert(cfg._secondaryEthInterface);
            streams.push_back(std::move(stream));
        }
        if (streams.empty()) throw std::runtime_error("NSE_Feed_Recorder_Settings is empty");

        if (options.timestamp_source == TimestampSource::Hardware) {
            for (const auto &ip : interfaces) {
                const std::string ifname = InterfaceNameForAddress(ip);
                std::string       error;
                if (ifname.empty()) {
                    std::cerr << "[WARN] no local interface has address " << ip
                              << "; cannot enable NIC timestamping, kernel timestamps will be used" << std::endl;
                } else if (!EnableNicRxHardwareTimestamping(ifname, error)) {
                    std::cerr << "[WARN] " << error << "; kernel timestamps will be used for packets on " << ifname
                              << std::endl;
                } else {
                    std::cout << "NIC timestamping  : enabled on " << ifname << " (" << ip << ")" << std::endl;
                }
            }
        }

        // Open every socket and file before starting, so a bad config fails immediately.
        for (auto &stream : streams) {
            auto &cfg      = stream.config;
            stream.stats   = std::make_unique<StreamStats>();
            stream.writer  = std::make_unique<FileWriter>(dateFolder, cfg._streamId, cfg._derivativeType,
                                                         writeBufferBytes, flushIntervalNs, *stream.stats);
            stream.receiver = std::make_unique<UDPReceiver>(cfg._derivativeType, cfg._iPAddress,
                                                            cfg._secondaryEthInterface, cfg._secondaryPort,
                                                            cfg._streamId, options, *stream.writer, *stream.stats);
            stream.receiver->SetupSocket();
            std::cout << "Stream " << cfg._derivativeType << "_" << cfg._streamId << " : " << cfg._iPAddress << ":"
                      << cfg._secondaryPort << " via " << cfg._secondaryEthInterface << " core " << cfg._coreAffinity
                      << " -> " << stream.writer->DataPath() << std::endl;
        }
    } catch (const std::exception &ex) {
        std::cerr << "[FATAL] " << ex.what() << std::endl;
        return 1;
    }

    struct sigaction sa{};
    sa.sa_handler = OnSignal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);

    std::vector<std::thread> threads;
    threads.reserve(streams.size());
    for (auto &stream : streams) threads.emplace_back(RunStream, std::ref(stream));
    std::cout << "Recording " << streams.size() << " streams. Ctrl+C / SIGTERM to stop." << std::endl;

    std::map<const Stream *, uint64_t> previous;
    auto nextStats = std::chrono::steady_clock::now() + std::chrono::seconds(statsIntervalSec);
    while (!g_stop.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        if (std::chrono::steady_clock::now() >= nextStats) {
            PrintStats(streams, statsIntervalSec, previous);
            nextStats += std::chrono::seconds(statsIntervalSec);
        }
    }

    std::cout << "Stopping, flushing files..." << std::endl;
    for (auto &t : threads) t.join();  // each worker flushes its buffer before returning
    PrintStats(streams, statsIntervalSec, previous);
    streams.clear();  // close sockets and files
    std::cout << "Done." << std::endl;
    return 0;
}
