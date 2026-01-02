#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include <unordered_map>

#include "logforge/aggregator.hpp"

namespace logforge {

struct MetricsSnapshot {
  // Cumulative (monotonic within process)
  std::uint64_t runs_total = 0;
  std::uint64_t total_lines_processed = 0;
  std::uint64_t total_lines_parsed = 0;
  std::uint64_t total_lines_invalid = 0;

  // Optional: breakdowns as counters (good for dashboards)
  std::vector<std::pair<int, std::uint64_t>> total_status_counts;

  // Last run (snapshot)
  std::uint64_t last_run_lines = 0;
  std::uint64_t last_run_lines_parsed = 0;
  std::uint64_t last_run_lines_invalid = 0;
  double last_run_parse_seconds = 0.0;
  double last_run_throughput_lines_per_sec = 0.0;
  LatencyStats last_run_latency;

  std::vector<std::pair<int, std::uint64_t>> last_run_status_counts;
  std::vector<std::pair<std::string, std::uint64_t>> last_run_top_endpoints;
};

class MetricsStore {
public:
  void update_from_report(const Report& r, double parse_seconds, double throughput_lines_per_sec);
  MetricsSnapshot snapshot(int top_n) const;

private:
  mutable std::mutex mu_;

  std::uint64_t runs_total_ = 0;
  std::uint64_t total_lines_processed_ = 0;
  std::uint64_t total_lines_parsed_ = 0;
  std::uint64_t total_lines_invalid_ = 0;

  std::unordered_map<int, std::uint64_t> total_status_counts_;

  Report last_report_;
  double last_parse_seconds_ = 0.0;
  double last_throughput_lps_ = 0.0;
};

// Prometheus text format (0.0.4)
std::string to_prometheus_text(const MetricsSnapshot& s);

}  // namespace logforge
