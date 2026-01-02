#include <catch2/catch_test_macros.hpp>

#include "logforge/parser_nginx.hpp"

TEST_CASE("NginxParser parses line with many extra fields (request_time as last token)") {
  logforge::NginxParser p;

  const char* line =
      "198.51.100.1 - - [02/Feb/2025:09:10:11 -0300] "
      "\"GET /api/checkout HTTP/1.1\" 200 1234 \"-\" \"Mozilla/5.0 (X11; Linux x86_64)\" "
      "rt=0.120 uct=0.050 uht=0.060 urt=0.110 0.120";

  auto e = p.parse_line(line);
  REQUIRE(e.has_value());
  CHECK(e->endpoint == "/api/checkout");
  CHECK(e->status == 200);
  CHECK(e->latency_ms == 120);
  CHECK(e->minute_key == "2025-02-02 09:10");
}

TEST_CASE("NginxParser accepts redirects and very small request_time") {
  logforge::NginxParser p;

  const char* line =
      "203.0.113.9 - - [01/Jan/2025:00:00:00 -0300] "
      "\"GET /login HTTP/1.1\" 301 0 \"-\" \"curl/8.4\" 0.000   ";

  auto e = p.parse_line(line);
  REQUIRE(e.has_value());
  CHECK(e->endpoint == "/login");
  CHECK(e->status == 301);
  CHECK(e->latency_ms == 0);
}

TEST_CASE("NginxParser marks invalid when status is not numeric") {
  logforge::NginxParser p;

  const char* line =
      "127.0.0.1 - - [01/Jan/2025:00:00:01 -0300] "
      "\"GET /health HTTP/1.1\" ABC 0 \"-\" \"curl\" 0.010";

  auto e = p.parse_line(line);
  CHECK_FALSE(e.has_value());
}
