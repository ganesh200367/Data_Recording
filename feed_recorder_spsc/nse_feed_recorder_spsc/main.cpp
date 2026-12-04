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
#include <optional>
#include <set>
#include <sstream>
#include <thread>
#include <vector>

#include "FileWriter.hpp"
#include "NSE_FeedRecorderSettings.hpp"
#include "SpscQueue.hpp"
#include "StreamStats.hpp"
#include "StreamWriter.hpp"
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

// One recorded stream: receiver thread -> SPSC queue -> writer thread -> files.
struct Stream {
    NSE_Configurations                     config;
    std::unique_ptr<StreamStats>           stats;
    std::unique_ptr<SpscQueue<PacketSlot>> queue;
    std::unique_ptr<FileWriter>            file_writer;
    std::unique_ptr<StreamWriter>          writer;
    std::unique_ptr<UDPReceiver>           receiver;

    [[nodiscard]] auto Name() const -> std::string {
        return config._derivativeType + "_" + std::to_string(config._streamId);
    }
};

void PinToCore(int core_, const std::string &who_) {
    if (core_ < 0) return;
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(core_, &cpuset);
    if (pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset) != 0) {
        std::cerr << "[WARN] " << who_ << ": could not pin to core " << core_ << std::endl;
    }
}

void RunReceiver(Stream &stream_) {
    PinToCore(stream_.config._coreAffinity, stream_.Name() + " receiver");
    stream_.stats->receiver_running.store(true);
    try {
        stream_.receiver->Run(g_stop);
    } catch (const std::exception &ex) {
        std::cerr << "[ERROR] " << stream_.Name() << " receiver stopped: " << ex.what() << std::endl;
    }
    stream_.stats->receiver_running.store(false);
    stream_.stats->receiver_done.store(true, std::memory_order_release);  // also on the error path
}

void RunWriter(Stream &stream_) {
    PinToCore(stream_.config._writerCoreAffinity, stream_.Name() + " writer");
    stream_.stats->writer_running.store(true);
    try {
        stream_.writer->Run();
    } catch (const std::exception &ex) {
        std::cerr << "[ERROR] " << stream_.Name() << " writer stopped: " << ex.what() << std::endl;
    }
    stream_.stats->writer_running.store(false);
}

void PrintStats(const std::vector<std::unique_ptr<Stream>> &streams_, double interval_sec_,
                std::map<const Stream *, uint64_t> &prev_) {
    std::ostringstream out;
    out << "---- " << TodayString() << " stats ----\n";
    for (const auto &sp : streams_) {
        const auto &s       = *sp;
        const auto &st      = *s.stats;
        const auto  packets = st.packets_written.load(std::memory_order_relaxed);
        const auto  rate    = static_cast<double>(packets - prev_[&s]) / interval_sec_;
        prev_[&s]           = packets;
        out << std::left << std::setw(6) << s.Name() << (st.receiver_running.load() ? "" : " RX-STOPPED")
            << (st.writer_running.load() ? "" : " WR-STOPPED")
            << " seq=" << st.last_sequence.load(std::memory_order_relaxed)
            << " pkts=" << packets << " (" << static_cast<uint64_t>(rate) << "/s)"
            << " q=" << s.queue->SizeApprox() << " q_peak=" << st.queue_peak.load(std::memory_order_relaxed)
            << " q_drops=" << st.queue_drops.load(std::memory_order_relaxed)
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

void PrintUsage(const char *program_) {
    std::cerr << "Usage: " << program_ << " <config.json> [--compress | --no-compress] [--compress-level N]\n"
              << "  --compress           write <stream>_data.bin.zst (zstd) instead of <stream>_data.bin\n"
              << "  --no-compress        write plain .bin even if the config enables compression\n"
              << "  --compress-level N   zstd level 1 (fastest) .. 19 (smallest), default 3\n"
              << "Flags override the \"compression\" / \"compression_level\" config keys." << std::endl;
}

}  // namespace

auto main(int argc, char *argv[]) -> int {
    const char *configPath = nullptr;
    std::optional<Compression> cliCompression;
    std::optional<int>         cliCompressionLevel;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--compress") {
            cliCompression = Compression::Zstd;
        } else if (arg == "--no-compress") {
            cliCompression = Compression::None;
        } else if (arg == "--compress-level" && i + 1 < argc) {
            try {
                cliCompressionLevel = std::stoi(argv[++i]);
            } catch (const std::exception &) {
                std::cerr << "--compress-level needs a number, got '" << argv[i] << "'" << std::endl;
                return 1;
            }
        } else if (arg == "-h" || arg == "--help") {
            PrintUsage(argv[0]);
            return 0;
        } else if (!arg.empty() && arg[0] != '-' && configPath == nullptr) {
            configPath = argv[i];
        } else {
            std::cerr << "Unknown argument '" << arg << "'" << std::endl;
            PrintUsage(argv[0]);
            return 1;
        }
    }
    if (configPath == nullptr) {
        PrintUsage(argv[0]);
        return 1;
    }

    std::vector<std::unique_ptr<Stream>> streams;
    std::string                          dateFolder;
    ReceiverOptions                      options;
    WriterOptions                        writerOptions;
    size_t                               queueCapacity = 1 << 18;  // 262144 slots x 64 B = 16 MB per stream
    size_t              writeBufferBytes = 1 << 20;
    int64_t             flushIntervalNs  = 1'000'000;  // 1 ms
    int                 statsIntervalSec = 30;
    CompressionOptions  compression;

    try {
        std::ifstream file(configPath);
        if (!file.is_open()) throw std::runtime_error(std::string("could not open config file ") + configPath);
        JsonT config = JsonT::parse(file);

        const std::string baseFolder = Trim(config.at("base_path").get<std::string>());
        options.timestamp_source = ParseTimestampSource(config.value("timestamp_source", std::string("hardware")));
        options.hw_timestamp_offset_ns = config.value("hw_timestamp_offset_ns", int64_t{0});
        options.socket_rcvbuf_bytes    = config.value("socket_rcvbuf_bytes", 64 << 20);
        options.busy_poll              = config.value("busy_poll", true);
        writeBufferBytes               = config.value("write_buffer_bytes", size_t{1} << 20);
        flushIntervalNs                = config.value("flush_interval_us", int64_t{1000}) * 1000;
        statsIntervalSec               = config.value("stats_interval_sec", 30);
        queueCapacity                  = config.value("spsc_queue_capacity", queueCapacity);
        writerOptions.idle_sleep_us    = config.value("writer_idle_sleep_us", 50);
        if (writerOptions.idle_sleep_us < 0) throw std::runtime_error("writer_idle_sleep_us must be >= 0");
        if (writeBufferBytes < 4096) throw std::runtime_error("write_buffer_bytes must be >= 4096");
        if (statsIntervalSec < 1) throw std::runtime_error("stats_interval_sec must be >= 1");
        compression.type  = cliCompression.value_or(ParseCompression(config.value("compression", std::string("none"))));
        compression.level = cliCompressionLevel.value_or(config.value("compression_level", 3));
        if (compression.level < 1 || compression.level > 19) {
            throw std::runtime_error("compression_level must be 1..19, got " + std::to_string(compression.level));
        }

        dateFolder = baseFolder + "/" + TodayString();
        std::filesystem::create_directories(dateFolder);

        std::cout << "Config            : " << configPath << "\n"
                  << "Output folder     : " << dateFolder << "\n"
                  << "Timestamp source  : " << ToString(options.timestamp_source) << "\n"
                  << "Compression       : " << ToString(compression.type);
        if (compression.type == Compression::Zstd) std::cout << " level " << compression.level;
        std::cout << "\n"
                  << "SPSC queue        : " << queueCapacity << " slots/stream ("
                  << (queueCapacity * sizeof(PacketSlot)) / (1 << 20) << " MB)\n";

        std::set<std::pair<std::string, uint16_t>> seenIds;
        std::set<std::string>                      interfaces;
        for (const auto &setting : config.at("NSE_Feed_Recorder_Settings")) {
            auto  stream                = std::make_unique<Stream>();
            auto &cfg                   = stream->config;
            cfg._derivativeType        = Trim(setting.at("DerivativeType").get<std::string>());
            cfg._iPAddress             = Trim(setting.at("secondary_ip").get<std::string>());
            cfg._secondaryEthInterface = Trim(setting.at("interface").get<std::string>());
            cfg._secondaryPort         = setting.at("secondary_port").get<uint16_t>();
            cfg._streamId              = setting.at("stream_id").get<uint16_t>();
            cfg._coreAffinity          = setting.value("core_affinity", -1);
            cfg._writerCoreAffinity    = setting.value("writer_core_affinity", -1);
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
        for (auto &sp : streams) {
            auto &stream       = *sp;
            auto &cfg          = stream.config;
            stream.stats       = std::make_unique<StreamStats>();
            stream.queue       = std::make_unique<SpscQueue<PacketSlot>>(queueCapacity);
            stream.file_writer = std::make_unique<FileWriter>(dateFolder, cfg._streamId, cfg._derivativeType,
                                                              writeBufferBytes, flushIntervalNs, compression,
                                                              *stream.stats);
            stream.writer      = std::make_unique<StreamWriter>(*stream.queue, *stream.file_writer, *stream.stats,
                                                           writerOptions);
            stream.receiver    = std::make_unique<UDPReceiver>(cfg._derivativeType, cfg._iPAddress,
                                                            cfg._secondaryEthInterface, cfg._secondaryPort,
                                                            cfg._streamId, options, *stream.queue, *stream.stats);
            stream.receiver->SetupSocket();
            std::cout << "Stream " << stream.Name() << " : " << cfg._iPAddress << ":" << cfg._secondaryPort << " via "
                      << cfg._secondaryEthInterface << " rx core " << cfg._coreAffinity << " writer core "
                      << cfg._writerCoreAffinity << " -> " << stream.file_writer->DataPath() << std::endl;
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

    // Writers first, so every queue has a consumer before packets start arriving.
    std::vector<std::thread> writerThreads;
    std::vector<std::thread> receiverThreads;
    writerThreads.reserve(streams.size());
    receiverThreads.reserve(streams.size());
    for (auto &stream : streams) writerThreads.emplace_back(RunWriter, std::ref(*stream));
    for (auto &stream : streams) receiverThreads.emplace_back(RunReceiver, std::ref(*stream));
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
    for (auto &t : receiverThreads) t.join();  // stop receiving; each marks its queue as finished
    for (auto &t : writerThreads) t.join();    // each writer drains its queue and flushes before returning
    PrintStats(streams, statsIntervalSec, previous);
    streams.clear();  // close sockets and files
    std::cout << "Done." << std::endl;
    return 0;
}
