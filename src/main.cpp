#include <atomic>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "logforge/aggregator.hpp"
#include "logforge/buffered_reader.hpp"
#include "logforge/parser_nginx.hpp"
#include "logforge/report_writer.hpp"

#include "logforge/http_server.hpp"
#include "logforge/metrics.hpp"

using SteadyClock = std::chrono::steady_clock;

static void usage() {
  std::cout
      << "LogForge\n"
      << "Uso:\n"
      << "  logforge --in <arquivo.log> --out <diretorio_saida> [--top N] [--bench]\n"
      << "  logforge --serve --in <arquivo.log> [--top N] [--port 8080] [--refresh-ms 0]\n\n"
      << "Exemplo:\n"
      << "  logforge --in data/sample_nginx.log --out out --top 20\n";
}

static std::string arg_value(const std::vector<std::string>& args, const std::string& key,
                             const std::string& def = "") {
  for (std::size_t i = 0; i + 1 < args.size(); ++i) {
    if (args[i] == key) return args[i + 1];
  }
  return def;
}

static bool has_flag(const std::vector<std::string>& args, const std::string& flag) {
  for (auto& a : args) if (a == flag) return true;
  return false;
}

static int arg_int(const std::vector<std::string>& args, const std::string& key, int def) {
  auto v = arg_value(args, key, "");
  if (v.empty()) return def;
  try { return std::stoi(v); } catch (...) { return def; }
}

static bool arg_int_nonneg(const std::vector<std::string>& args, const std::string& key, int& out) {
  auto v = arg_value(args, key, "");
  if (v.empty()) return false;
  try {
    auto x = std::stoi(v);
    out = (x < 0) ? 0 : x;
    return true;
  } catch (...) {
    return false;
  }
}

static logforge::Report parse_once(const std::string& in_path, int top_n, logforge::MetricsStore* metrics) {
  logforge::BufferedLineReader reader(in_path);
  if (!reader.ok()) {
    throw std::runtime_error("não foi possível abrir: " + in_path);
  }

  logforge::NginxParser parser;
  logforge::Aggregator agg(top_n);

  std::string line;
  auto t0 = SteadyClock::now();

  while (reader.next_line(line)) {
    auto entry = parser.parse_line(line);
    if (entry) agg.add_valid(*entry);
    else agg.add_invalid();
  }

  auto report = agg.finalize();
  auto t1 = SteadyClock::now();

  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
  const double sec = (ms > 0) ? (ms / 1000.0) : 0.0;
  const double lps = (sec > 0.0) ? (static_cast<double>(report.total_lines) / sec) : 0.0;

  if (metrics) metrics->update_from_report(report, sec, lps);
  return report;
}

static void install_sigint_handler(std::atomic_bool* stop_flag) {
  std::signal(SIGINT, +[](int) {
    // NOP: o handler real é instalado via lambda abaixo.
  });
  // workaround: C signal handlers can't capture. We'll set a global pointer.
  static std::atomic_bool* g_stop = nullptr;
  g_stop = stop_flag;
  std::signal(SIGINT, +[](int) {
    if (g_stop) g_stop->store(true);
  });
}

int main(int argc, char** argv) {
  std::vector<std::string> args(argv + 1, argv + argc);

  if (has_flag(args, "--help") || has_flag(args, "-h") || args.empty()) {
    usage();
    return 0;
  }

  const bool serve = has_flag(args, "--serve") || has_flag(args, "--serve-metrics") || has_flag(args, "--metrics");

  const std::string in_path = arg_value(args, "--in", "");
  const std::string out_dir = arg_value(args, "--out", "out");
  const int top_n = arg_int(args, "--top", 20);
  const bool bench = has_flag(args, "--bench");

  int port = 8080;
  (void)arg_int_nonneg(args, "--port", port);

  int refresh_ms = 0;
  (void)arg_int_nonneg(args, "--refresh-ms", refresh_ms);

  if (in_path.empty()) {
    std::cerr << "Erro: --in é obrigatório.\n\n";
    usage();
    return 2;
  }

  if (serve) {
    // 1) Start with an initial parse (so /metrics is not empty).
    logforge::MetricsStore metrics;

    try {
      (void)parse_once(in_path, top_n, &metrics);
    } catch (const std::exception& e) {
      std::cerr << "Erro: " << e.what() << "\n";
      return 2;
    }

    std::atomic_bool stop{false};
    install_sigint_handler(&stop);

    // 2) Optional refresh loop: re-parse the same file to simulate a live stream.
    std::thread worker;
    if (refresh_ms > 0) {
      worker = std::thread([&] {
        while (!stop.load()) {
          try {
            (void)parse_once(in_path, top_n, &metrics);
          } catch (...) {
            // keep server alive even if a single cycle fails
          }
          for (int slept = 0; slept < refresh_ms && !stop.load(); slept += 50) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
          }
        }
      });
    }

    // 3) HTTP server.
    logforge::SimpleHttpServer server;
    server.on_get([&](std::string_view path) {
      if (path == "/" || path == "/health" || path == "/healthz") {
        return logforge::HttpResponse{200, "text/plain; charset=utf-8", "ok\n"};
      }
      if (path == "/metrics") {
        auto snap = metrics.snapshot(top_n);
        return logforge::HttpResponse{200, "text/plain; version=0.0.4; charset=utf-8",
                                      logforge::to_prometheus_text(snap)};
      }
      return logforge::HttpResponse{404, "text/plain; charset=utf-8", "not found\n"};
    });

    std::cout << "Serving metrics on 0.0.0.0:" << port << "  (/metrics)\n";
    std::cout << "  input=" << in_path << " top=" << top_n << " refresh_ms=" << refresh_ms << "\n";
    std::cout << "  ctrl+c to stop\n";

    if (!server.start(static_cast<std::uint16_t>(port), &stop)) {
      std::cerr << "Erro: não foi possível iniciar o servidor HTTP na porta " << port << "\n";
      stop.store(true);
      if (worker.joinable()) worker.join();
      return 3;
    }

    stop.store(true);
    if (worker.joinable()) worker.join();
    return 0;
  }

  std::filesystem::create_directories(out_dir);

  logforge::MetricsStore metrics;
  logforge::Report report;
  try {
    report = parse_once(in_path, top_n, &metrics);
  } catch (const std::exception& e) {
    std::cerr << "Erro: " << e.what() << "\n";
    return 2;
  }

  auto snap = metrics.snapshot(top_n);
  const auto ms = static_cast<long long>(snap.last_run_parse_seconds * 1000.0);
  const double sec = snap.last_run_parse_seconds;
  const double lps = snap.last_run_throughput_lines_per_sec;

  if (bench) {
    std::cout << "BENCH\n";
    std::cout << "  linhas: " << report.total_lines << "\n";
    std::cout << "  invalidas: " << report.invalid_lines << "\n";
    std::cout << "  tempo: " << ms << " ms\n";
    std::cout << "  throughput: " << lps << " linhas/s\n";
    return 0;
  }

  // Escreve relatórios
  if (!logforge::write_report_json(report, out_dir, top_n)) {
    std::cerr << "Erro: falhou ao escrever report.json\n";
    return 3;
  }
  if (!logforge::write_report_csv(report, out_dir, top_n)) {
    std::cerr << "Erro: falhou ao escrever CSVs\n";
    return 3;
  }

  std::cout << "OK ✅\n";
  std::cout << "  total_lines=" << report.total_lines
            << " parsed=" << report.parsed_lines
            << " invalid=" << report.invalid_lines << "\n";
  std::cout << "  latency_ms: count=" << report.latency.count
            << " avg=" << report.latency.avg_ms
            << " p95~=" << report.latency.p95_ms << "\n";
  std::cout << "  wrote: " << out_dir << "/report.json + CSVs\n";
  std::cout << "  time: " << ms << " ms (" << lps << " linhas/s)\n";

  return 0;
}
