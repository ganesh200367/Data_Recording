#include "TBTStructure.hpp"
#include <arpa/inet.h>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>
#include <zlib.h>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <queue>
#include <sched.h>
#include <pthread.h>

// Shared mutex for thread-safe writing
std::mutex output_mutex;
using json = nlohmann::json;
namespace fs = std::filesystem;
std::chrono::system_clock::time_point custom_epoch_1980 =
    std::chrono::system_clock::time_point{} +
    std::chrono::seconds(315532800); // Seconds from 1970 to 1980

std::string formatMyNanosFrom1980(uint64_t nanos, const std::string & derivative ) {
  // Calculate the duration from the custom epoch in nanoseconds
  auto duration_since_1980 = std::chrono::nanoseconds(nanos);

  // Calculate the time point based on the custom epoch
  auto time_point = custom_epoch_1980 + duration_since_1980;

  // Adjust for IST (Indian Standard Time) by adding 5 hours and 30 minutes
  auto ist_offset = std::chrono::hours(5) + std::chrono::minutes(30);
 // if(derivative=="FO"){
      time_point -= ist_offset;
 // }

  std::time_t time_t_format = std::chrono::system_clock::to_time_t(time_point);

  std::ostringstream oss;
  oss << std::put_time(std::localtime(&time_t_format), "%Y-%m-%dT%H:%M:%S");

  auto remaining_nanos = nanos % 1'000'000'000;

  oss << '.' << std::setw(9) << std::setfill('0') << remaining_nanos;

  return oss.str();
}


struct Job {
    std::string date;
    int core;
};

bool incrementDate(std::string &date) {
    int y = std::stoi(date.substr(0, 4));
    int m = std::stoi(date.substr(4, 2));
    int d = std::stoi(date.substr(6, 2));

    std::tm t = {};
    t.tm_year = y - 1900;
    t.tm_mon = m - 1;
    t.tm_mday = d + 1;

    std::time_t time_val = std::mktime(&t);
    if (time_val == -1) return false;

    std::tm *next = std::localtime(&time_val);
    std::ostringstream oss;
    oss << std::put_time(next, "%Y%m%d");
    date = oss.str();
    return true;
}

void setThreadAffinity(int core_id) {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(core_id, &cpuset);
    pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset);
}

std::queue<Job> jobQueue;
std::mutex queueMutex;
std::condition_variable queueCV;
std::atomic<bool> done(false);

bool isLastTimestampBefore1530(int64_t lastTimestamp,const std::string & derivative) {
    std::string ts = formatMyNanosFrom1980(lastTimestamp, derivative);  
    // Example: "2025-01-07T16:25:15.128266600"

    int hour   = std::stoi(ts.substr(11, 2));
    int minute = std::stoi(ts.substr(14, 2));

    // If hour < 15 OR (hour == 15 && minute < 30)
    if (hour < 15) return true;
    if (hour == 15 && minute < 30) return true;

    return false;  // OK (>= 15:30)
}


void ProcessCompressedfromstart(const std::string &tbt_file,
                                const std::string &output_file, uint16_t core,const std::string&  date, const std::string & derivative) {
   //CpuAffinity(core+40);
  std::ofstream out(output_file,std::ios::app);
//   std::lock_guard<std::mutex> lock(output_mutex);
  out << tbt_file << std::endl;

gzFile gzfile = gzopen(tbt_file.c_str(), "rb");
  if (!gzfile) {
    std::lock_guard<std::mutex> lock(output_mutex);
    out << "Failed to open compressed file: " << tbt_file << "\n";
    return;
  }
  int trade_count = 0; // Counter for trade messages
  int order_count = 0;
  int both_count = 0; // Counter for order messages
  int count = 0;
  uint64_t first_timestamp = 0;
  uint32_t first_sequence_number = 0;
  uint64_t last_timestamp = 0;
  uint32_t expected_sequence = 1;
  // uint32_t missing_sequence = 0;
  uint32_t total_missing_sequence=0;

  while (true) {
    StreamHeader header;
    char buf[sizeof(header)];
    int bytes_read = gzread(gzfile, buf, sizeof(header));

    if (bytes_read == 0)
      break; // End of file or error

    if (bytes_read < sizeof(header)) {
      std::cerr << "Byte error: " << bytes_read << std::endl;
      break; // End of file or error
    }

    auto *headerbuffer = reinterpret_cast<StreamHeader *>(buf);
    if (count == 0) {
      first_sequence_number = headerbuffer->seqNo;
    }
    if (headerbuffer->seqNo != expected_sequence) {
      // std::cout << "Expected Sequence :" << expected_sequence << std::endl;
      // std::cout << "Sequence No :" << headerbuffer->seqNo << std::endl;
     uint32_t missing_sequence = (headerbuffer->seqNo-expected_sequence);
     total_missing_sequence+=missing_sequence;
    }
    if (expected_sequence > headerbuffer->seqNo) {
      std::cout << "invalid Sequence :" << headerbuffer->seqNo << std::endl;
    }
    if (headerbuffer->msglength == 38) {
      OrderMessage ordermessage;
      char buf[sizeof(ordermessage)];
      gzread(gzfile, buf, sizeof(ordermessage));
      auto orderbuffer = reinterpret_cast<OrderMessage *>(buf);
      if (count == 0) {
        first_timestamp = orderbuffer->timestamp;
      }
      ++count;
      last_timestamp = orderbuffer->timestamp;
    } else if (headerbuffer->msglength == 45) {
      TradeMessage trademsg;
      char buf[sizeof(TradeMessage)];
      gzread(gzfile, buf, sizeof(TradeMessage));
      auto tradebuffer = reinterpret_cast<TradeMessage *>(buf);

      if (count == 0) {
        first_timestamp = tradebuffer->timestamp;
      }
      ++count;
      last_timestamp = tradebuffer->timestamp;
    } else {
      gzseek(gzfile, headerbuffer->msglength,
             SEEK_CUR); // Skip invalid messages
    }
    expected_sequence = headerbuffer->seqNo + 1;
  }

  gzclose(gzfile);

  std::lock_guard<std::mutex> lock(output_mutex);

  out << "StreamId: " << core << "\n";
  out << "First Sequence No: " << first_sequence_number << "\n";
  out << "First Timestamp: "<< first_timestamp<<"\n"; 
  out << "First Timestamp [IST]: "<<formatMyNanosFrom1980(first_timestamp, derivative)<<"\n";
  out << "Last Timestamp: " << last_timestamp << "\n";
  out << "Last Timestamp [IST]: " << formatMyNanosFrom1980(last_timestamp, derivative) << "\n";
  out << "No of Missing Sequences: " <<total_missing_sequence  << "\n";
  out << "-------------------------------------\n";
  bool seq_ok   = (first_sequence_number == 1);
  bool time_ok  = !isLastTimestampBefore1530(last_timestamp,derivative);

  if (seq_ok && time_ok) {
//      std::cout << "[OK] Data Complete for " << date << " on Stream " << core << "\n";
  } else {
      std::cout << "[MISSING] Data Missing for " << date << " on Stream " << core << "\n";

      if (!seq_ok)
          std::cout << "   → First sequence number is NOT 1 (got " << first_sequence_number << ")\n";

      if (!time_ok)
          std::cout << "   → Last timestamp < 15:30 IST (" 
                    << formatMyNanosFrom1980(last_timestamp,derivative) << ")\n";
  }
  }
void workerThread(int cpu_id,const std::string & derivative , const std::string & base_path, const std::string & log_path) {
    

    while (true) {
        Job job;

        { // Lock queue
            std::unique_lock<std::mutex> lock(queueMutex);
            queueCV.wait(lock, [] { return !jobQueue.empty() || done.load(); });

            if (jobQueue.empty()) {
                return; // No more jobs
            }

            job = jobQueue.front();
            jobQueue.pop();
        }

        std::string shared_output_file =log_path + "/" + job.date + "_"+derivative+".txt";
        std::string input_file =
            base_path + job.date +
            "/merge/"+derivative+"_merge_" + std::to_string(job.core) + ".bin.gz";

        ProcessCompressedfromstart(input_file, shared_output_file, job.core,job.date,derivative);
    }
}


int main(int argc, char *argv[])
{
    // ✅ Expect config file as argument
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <config.json>\n";
        return 1;
    }

    std::string config_path = argv[1];

    // ✅ Open config file
    std::ifstream config_file(config_path);
    if (!config_file.is_open()) {
        std::cerr << "❌ Failed to open config file: " << config_path << "\n";
        return 1;
    }

    // ✅ Parse JSON
    json config;
    try {
        config_file >> config;
    } catch (const std::exception &e) {
        std::cerr << "❌ JSON parse error: " << e.what() << "\n";
        return 1;
    }

    // ✅ Validate required fields
    if (!config.contains("stream") ||
        !config.contains("start_date") ||
        !config.contains("end_date")) {

        std::cerr << "❌ Missing required fields in config file\n";
        return 1;
    }

    // ✅ Read values
    int stream = config["stream"].get<int>();
    std::string start_date = config["start_date"].get<std::string>();
    std::string end_date   = config["end_date"].get<std::string>();
    std::string derivative =config["derivative"].get<std::string>();
    std::string base_path =config["base_path"].get<std::string>();
    std::string log_path =config["log_path"].get<std::string>();
    int32_t total_stream =config["num_stream"].get<int32_t>();

    // ✅ Debug print
    std::cout << "Config File : " << config_path << "\n"
              << "Stream      : " << stream << "\n"
              << "Start Date  : " << start_date << "\n"
              << "End Date    : " << end_date << "\n";

    // ----------------------
    // BUILD JOB QUEUE
    // ----------------------
    {
        std::string date = start_date;
        while (date <= end_date) {
            int start_core = (stream == 0 ? 1 : stream);
            int max_core   = (stream == 0 ? total_stream : stream);

            for (int core = start_core; core <= max_core; ++core)
                jobQueue.push({date, core});

            incrementDate(date);
        }
    }

    // ----------------------
    // START WORKER THREADS
    // ----------------------
    int num_threads = std::thread::hardware_concurrency();
    if (num_threads == 0) num_threads = total_stream;

    std::vector<std::thread> threads;
    for (int i = 0; i < num_threads; ++i)
        threads.emplace_back(workerThread, i,derivative,base_path,log_path);

    // Notify workers that all jobs are inserted
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        done.store(true);
    }
    queueCV.notify_all();

    // Wait for threads
    for (auto &t : threads)
        t.join();

    std::cout << "All jobs completed. Exiting.\n";
    return 0;
}
