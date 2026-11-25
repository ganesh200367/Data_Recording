#pragma once

#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <iomanip>
#include <cmath>
#include <unordered_map>

namespace aef {
namespace infra {
namespace net {

/**
 * @class RecordingAnalyzer
 * @brief Post-recording analysis tool for drop detection, latency analysis, etc.
 * 
 * Usage:
 *   RecordingAnalyzer analyzer("./recordings/stats_20260309_143215.csv");
 *   analyzer.detectDrops();
 *   analyzer.analyzeLatency();
 *   analyzer.analyzePerStream();
 */
class RecordingAnalyzer {
private:
    std::string csv_file_;
    std::vector<double> latencies_;
    std::vector<uint64_t> sequences_;
    uint64_t total_packets_;
    uint64_t drop_count_;

public:
    RecordingAnalyzer(const std::string& csv_filename);

    /**
     * @brief Load and analyze drops from CSV file
     */
    void detectDrops();

    /**
     * @brief Analyze latencies (SW - HW timestamp difference)
     */
    void analyzeLatency();

    /**
     * @brief Get per-stream statistics
     */
    void analyzePerStream();

    /**
     * @brief Generate comprehensive report
     */
    void generateReport();

private:
    std::vector<std::string> split(const std::string& str, char delimiter);
};

} // namespace net
} // namespace infra
} // namespace aef
