#include "logforge/http_server.hpp"

#include <cerrno>
#include <cstring>
#include <string>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

namespace logforge {

static std::string_view first_line(std::string_view req) {
  auto p = req.find("\r\n");
  if (p == std::string_view::npos) p = req.find('\n');
  if (p == std::string_view::npos) return req;
  return req.substr(0, p);
}

static std::string_view parse_path(std::string_view request) {
  // Expected: "GET /path HTTP/1.1"
  auto line = first_line(request);
  if (line.rfind("GET ", 0) != 0) return {};
  line.remove_prefix(4);
  auto sp = line.find(' ');
  if (sp == std::string_view::npos) return {};
  return line.substr(0, sp);
}

static const char* status_text(int code) {
  switch (code) {
    case 200: return "OK";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    default: return "OK";
  }
}

static std::string build_response(const HttpResponse& r) {
  std::string out;
  out.reserve(r.body.size() + 256);
  out += "HTTP/1.1 ";
  out += std::to_string(r.status);
  out += ' ';
  out += status_text(r.status);
  out += "\r\n";
  out += "Content-Type: ";
  out += r.content_type;
  out += "\r\n";
  out += "Content-Length: ";
  out += std::to_string(r.body.size());
  out += "\r\n";
  out += "Connection: close\r\n";
  out += "\r\n";
  out += r.body;
  return out;
}

bool SimpleHttpServer::start(std::uint16_t port, std::atomic_bool* stop_flag) {
  if (!stop_flag) return false;

  int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) return false;

  int yes = 1;
  ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(port);

  if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
    ::close(fd);
    return false;
  }
  if (::listen(fd, 64) < 0) {
    ::close(fd);
    return false;
  }

  while (!stop_flag->load()) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(fd, &set);
    timeval tv{};
    tv.tv_sec = 0;
    tv.tv_usec = 200 * 1000;  // 200ms tick
    int r = ::select(fd + 1, &set, nullptr, nullptr, &tv);
    if (r < 0) {
      if (errno == EINTR) continue;
      break;
    }
    if (r == 0) continue;

    sockaddr_in client{};
    socklen_t len = sizeof(client);
    int cfd = ::accept(fd, reinterpret_cast<sockaddr*>(&client), &len);
    if (cfd < 0) continue;

    char buf[8192];
    ssize_t n = ::recv(cfd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) {
      ::close(cfd);
      continue;
    }
    buf[n] = '\0';
    std::string_view req(buf, static_cast<std::size_t>(n));

    HttpResponse resp;

    auto path = parse_path(req);
    if (path.empty()) {
      resp.status = 405;
      resp.body = "method not allowed\n";
    } else if (handler_) {
      resp = handler_(path);
    } else {
      resp.status = 404;
      resp.body = "not found\n";
    }

    auto wire = build_response(resp);
    (void)::send(cfd, wire.data(), wire.size(), 0);
    ::close(cfd);
  }

  ::close(fd);
  return true;
}

}  // namespace logforge
