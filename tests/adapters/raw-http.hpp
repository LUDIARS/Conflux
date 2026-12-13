#pragma once
// Raw HTTP/1.1 client for real-socket server tests: lets a test send any Host / Origin header
// (portus::fetch always writes its own Host) and read the exact status, headers and body.
#include <chrono>
#include <cstddef>
#include <string>

#include "portus/http_message.hpp"
#include "portus/socket.hpp"

namespace conflux::test_http {

/** Host / Origin values are those of the configured port (4350), whatever port the test binds. */
inline const std::string HOST = "127.0.0.1:4350";

struct RawResponse {
  int status = 0;
  portus::Headers headers;
  std::string body;
};

/** One exchange over a fresh connection: writes `bytes`, reads until the server closes. */
inline RawResponse roundTrip(int port, const std::string& bytes, const std::string& address = "127.0.0.1") {
  const portus::socket_t fd = portus::connect_tcp(address, port, 5000);
  std::size_t sent = 0;
  while (sent < bytes.size()) {
    const long n = portus::socket_send(fd, bytes.data() + sent, bytes.size() - sent);
    if (n > 0) {
      sent += static_cast<std::size_t>(n);
    } else if (n < 0 && portus::last_error_would_block()) {
      if (portus::wait_socket(fd, portus::kWrite, 5000) == 0) break;
    } else {
      break;  // the server answered early and closed
    }
  }
  std::string in;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  char buf[16384];
  while (std::chrono::steady_clock::now() < deadline) {
    const long n = portus::socket_recv(fd, buf, sizeof buf);
    if (n > 0) {
      in.append(buf, static_cast<std::size_t>(n));
    } else if (n < 0 && portus::last_error_would_block()) {
      portus::wait_socket(fd, portus::kRead, 200);
    } else {
      break;
    }
  }
  portus::close_socket(fd);
  RawResponse out;
  portus::ResponseHead head;
  std::size_t consumed = 0;
  if (portus::parse_response_head(in, 64 * 1024, head, consumed) == portus::ParseResult::Ok) {
    out.status = head.status;
    out.headers = head.headers;
    out.body = in.substr(consumed);
  }
  return out;
}

inline std::string request(const std::string& method, const std::string& target, const std::string& headers = "Host: " + HOST + "\r\n",
                    const std::string& body = "") {
  std::string out = method + " " + target + " HTTP/1.1\r\n" + headers + "Connection: close\r\n";
  if (!body.empty() || method == "POST" || method == "PUT") out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  return out + "\r\n" + body;
}

}  // namespace conflux::test_http
