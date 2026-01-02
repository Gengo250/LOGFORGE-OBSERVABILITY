#include "logforge/metrics.hpp"

#include <algorithm>
#include <chrono>
#include <sstream>

namespace logforge {

void MetricsStore::update_from_report(const Report& r, double parse_seconds, double throughput_lines_per_sec) {
  std::lock_guard<std::mutex> lk(mu_);
  runs_total_++;
  total_lines_processed_ += r.total_lines;
  total_lines_parsed_ += r.parsed_lines;
  total_lines_invalid_ += r.invalid_lines;

  for (const auto& kv : r.status_counts) {
    total_status_counts_[kv.first] += kv.second;
  }

  last_report_ = r;
  last_parse_seconds_ = parse_seconds;
  last_throughput_lps_ = throughput_lines_per_sec;
}

static std::vector<std::pair<int, std::uint64_t>> sorted_status(const Report& r) {
  std::vector<std::pair<int, std::uint64_t>> v;
  v.reserve(r.status_counts.size());
  for (const auto& kv : r.status_counts) v.push_back(kv);
  std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first < b.first; });
  return v;
}

static std::vector<std::pair<std::string, std::uint64_t>> top_endpoints(const Report& r, int top_n) {
  std::vector<std::pair<std::string, std::uint64_t>> v;
  v.reserve(r.endpoint_counts.size());
  for (const auto& kv : r.endpoint_counts) v.push_back(kv);
  std::sort(v.begin(), v.end(), [](auto& a, auto& b) {
    if (a.second != b.second) return a.second > b.second;
    return a.first < b.first;
  });
  if (top_n > 0 && static_cast<int>(v.size()) > top_n) v.resize(static_cast<std::size_t>(top_n));
  return v;
}

MetricsSnapshot MetricsStore::snapshot(int top_n) const {
  std::lock_guard<std::mutex> lk(mu_);
  MetricsSnapshot s;

  s.runs_total = runs_total_;
  s.total_lines_processed = total_lines_processed_;
  s.total_lines_parsed = total_lines_parsed_;
  s.total_lines_invalid = total_lines_invalid_;
  {
    std::vector<std::pair<int, std::uint64_t>> v;
    v.reserve(total_status_counts_.size());
    for (const auto& kv : total_status_counts_) v.push_back(kv);
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first < b.first; });
    s.total_status_counts = std::move(v);
  }

  s.last_run_lines = last_report_.total_lines;
  s.last_run_lines_parsed = last_report_.parsed_lines;
  s.last_run_lines_invalid = last_report_.invalid_lines;
  s.last_run_parse_seconds = last_parse_seconds_;
  s.last_run_throughput_lines_per_sec = last_throughput_lps_;
  s.last_run_latency = last_report_.latency;
  s.last_run_status_counts = sorted_status(last_report_);
  s.last_run_top_endpoints = top_endpoints(last_report_, top_n);
  return s;
}

static std::string escape_label_value(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    switch (c) {
      case '\\': out += "\\\\"; break;
      case '"': out += "\\\""; break;
      case '\n': out += "\\n"; break;
      default: out += c; break;
    }
  }
  return out;
}

static void help(std::ostringstream& o, const char* name, const char* text) {
  o << "# HELP " << name << ' ' << text << "\n";
}
static void type(std::ostringstream& o, const char* name, const char* t) {
  o << "# TYPE " << name << ' ' << t << "\n";
}

std::string to_prometheus_text(const MetricsSnapshot& s) {
  std::ostringstream o;
  o.setf(std::ios::fixed);
  o.precision(6);

  help(o, "logforge_runs_total", "Total parse runs executed by this process.");
  type(o, "logforge_runs_total", "counter");
  o << "logforge_runs_total " << s.runs_total << "\n\n";

  help(o, "logforge_total_lines_processed", "Cumulative number of log lines processed (including invalid)." );
  type(o, "logforge_total_lines_processed", "counter");
  o << "logforge_total_lines_processed " << s.total_lines_processed << "\n";

  help(o, "logforge_total_lines_parsed", "Cumulative number of log lines successfully parsed." );
  type(o, "logforge_total_lines_parsed", "counter");
  o << "logforge_total_lines_parsed " << s.total_lines_parsed << "\n";

  help(o, "logforge_total_lines_invalid", "Cumulative number of invalid log lines." );
  type(o, "logforge_total_lines_invalid", "counter");
  o << "logforge_total_lines_invalid " << s.total_lines_invalid << "\n\n";

  help(o, "logforge_total_status_total", "Cumulative status code counts." );
  type(o, "logforge_total_status_total", "counter");
  for (const auto& kv : s.total_status_counts) {
    o << "logforge_total_status_total{code=\"" << kv.first << "\"} " << kv.second << "\n";
  }
  o << "\n";

  help(o, "logforge_last_run_lines", "Log lines processed in the most recent run." );
  type(o, "logforge_last_run_lines", "gauge");
  o << "logforge_last_run_lines " << s.last_run_lines << "\n";
  o << "logforge_last_run_lines_parsed " << s.last_run_lines_parsed << "\n";
  o << "logforge_last_run_lines_invalid " << s.last_run_lines_invalid << "\n\n";

  help(o, "logforge_last_run_parse_seconds", "Duration of the most recent parse run in seconds." );
  type(o, "logforge_last_run_parse_seconds", "gauge");
  o << "logforge_last_run_parse_seconds " << s.last_run_parse_seconds << "\n";

  help(o, "logforge_last_run_throughput_lines_per_sec", "Throughput of the most recent parse run (lines/sec)." );
  type(o, "logforge_last_run_throughput_lines_per_sec", "gauge");
  o << "logforge_last_run_throughput_lines_per_sec " << s.last_run_throughput_lines_per_sec << "\n\n";

  help(o, "logforge_last_run_status_total", "Status code counts in the most recent run." );
  type(o, "logforge_last_run_status_total", "gauge");
  for (const auto& kv : s.last_run_status_counts) {
    o << "logforge_last_run_status_total{code=\"" << kv.first << "\"} " << kv.second << "\n";
  }
  o << "\n";

  help(o, "logforge_last_run_top_endpoint_total", "Top endpoints counts in the most recent run (limited by --top)." );
  type(o, "logforge_last_run_top_endpoint_total", "gauge");
  for (const auto& kv : s.last_run_top_endpoints) {
    o << "logforge_last_run_top_endpoint_total{endpoint=\"" << escape_label_value(kv.first) << "\"} " << kv.second << "\n";
  }
  o << "\n";

  help(o, "logforge_last_run_latency_ms", "Latency summary (ms) in the most recent run." );
  type(o, "logforge_last_run_latency_ms", "gauge");
  // count is technically a counter, but treated as gauge for snapshot
  o << "logforge_last_run_latency_ms{stat=\"count\"} " << s.last_run_latency.count << "\n";
  o << "logforge_last_run_latency_ms{stat=\"min\"} " << s.last_run_latency.min_ms << "\n";
  o << "logforge_last_run_latency_ms{stat=\"avg\"} " << s.last_run_latency.avg_ms << "\n";
  o << "logforge_last_run_latency_ms{stat=\"p50\"} " << s.last_run_latency.p50_ms << "\n";
  o << "logforge_last_run_latency_ms{stat=\"p95\"} " << s.last_run_latency.p95_ms << "\n";
  o << "logforge_last_run_latency_ms{stat=\"p99\"} " << s.last_run_latency.p99_ms << "\n";
  o << "logforge_last_run_latency_ms{stat=\"max\"} " << s.last_run_latency.max_ms << "\n";

  return o.str();
}

}  // namespace logforge
