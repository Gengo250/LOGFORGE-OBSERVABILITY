#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace logforge {

struct HttpResponse {
  int status = 200;
  std::string content_type = "text/plain; charset=utf-8";
  std::string body;
};

// Tiny HTTP server (Linux/POSIX) for demo purposes.
//
// Goals:
//  - zero external deps
//  - Prometheus-friendly (/metrics)
//  - good enough for docker-compose demo
//
// Non-goals:
//  - TLS, keep-alive, HTTP/2, high concurrency
class SimpleHttpServer {
public:
  using GetHandler = std::function<HttpResponse(std::string_view path)>;

  void on_get(GetHandler h) { handler_ = std::move(h); }

  // Blocking call. Returns false if bind/listen fails.
  // The server exits when stop_flag becomes true.
  bool start(std::uint16_t port, std::atomic_bool* stop_flag);

private:
  GetHandler handler_;
};

}  // namespace logforge
