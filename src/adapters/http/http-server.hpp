#pragma once
/**
 * Portus-backed HTTP/1.1 listener: the C++ counterpart of the TS version's node-server. It only hands
 * requests to the transport-neutral conflux Router; routing, 404/405 and query semantics
 * stay in Conflux (cpp-conventions.md).
 *
 * Per request, like createNodeServer:
 *   1. no Host header → 400 with an empty body (what node's HTTP/1.1 parser answers);
 *   2. Host / Origin admission (admitWebRequest) → 403 before the body is looked at;
 *   3. body over MAX_BODY_BYTES → 413 {"error":"payload_too_large"};
 *   4. Router::handle; any exception (or a response node would refuse to write, i.e. an
 *      invalid header) → onError(error) + 500 {"error":"internal_error"}.
 *
 * Portus answers some requests itself before Conflux sees them (see PORTUS_LIMITS in
 * http-server.cpp for the exact list): malformed requests (400 text), chunked request bodies
 * (411), bodies over HttpServerOptions::transportBodyLimit (413 text), paths deeper than
 * MAX_PATH_SEGMENTS, methods outside SERVED_METHODS, or path segments with an invalid %-escape /
 * invalid UTF-8 (404 text "not found."), worker queue overflow (503 text).
 */
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

#include "adapters/config/web-access.hpp"
#include "adapters/http/http-types.hpp"
#include "adapters/http/router.hpp"
#include "portus/log.hpp"

namespace portus {
class HttpServer;
class LoopThread;
}  // namespace portus

namespace conflux::adapters::http {

/** Same limit as the TS version's node-server. */
inline constexpr std::size_t MAX_BODY_BYTES = 1'000'000;

/** Deepest path (non-empty segments) that reaches the conflux Router; deeper paths get Portus' text 404. */
inline constexpr std::size_t MAX_PATH_SEGMENTS = 64;

/** TS `onError: (error: unknown) => void`. Called on a worker thread; must not throw (a throw is swallowed). */
using ServerErrorHandler = std::function<void(std::exception_ptr error)>;

/** `error instanceof Error ? error.stack/message : String(error)` for logging an onError argument. */
std::string describeError(const std::exception_ptr& error);

struct HttpServerOptions {
  /** Threads that run Router::handle (handlers may block on Cc). Portus answers 503 when 1024 requests are queued. */
  std::size_t workerThreads = 8;
  /**
   * Bodies up to this size are buffered and checked against MAX_BODY_BYTES by Conflux (JSON 413 like TS).
   * Larger declared Content-Length values are refused by Portus itself with a text 413.
   */
  std::size_t transportBodyLimit = 4 * 1024 * 1024;
  /** In-flight handlers stop() waits for before closing connections. */
  int stopGraceMs = 10000;
  /** Portus access / failure log. Default: no output. */
  portus::Logger log;
};

/**
 * Owns its event loop thread. Lifecycle: construct → start() → ... → stop() (also run by the
 * destructor). Single use: start() after stop() throws.
 */
class HttpServer {
 public:
  HttpServer(Router router, config::WebAccess access, ServerErrorHandler onError, HttpServerOptions options = {});
  ~HttpServer();
  HttpServer(const HttpServer&) = delete;
  HttpServer& operator=(const HttpServer&) = delete;

  /**
   * Binds and starts serving on a background loop thread; returns the bound port (port 0 =
   * ephemeral). `host` is resolved with getaddrinfo and the first address is bound ("::1" works;
   * "::" is dual-stack where the OS allows it). Throws std::runtime_error when it cannot listen.
   */
  int start(int port, const std::string& host = "127.0.0.1");

  /**
   * Graceful shutdown (server.close): waits up to stopGraceMs for running handlers to finish so
   * their responses are written, then closes the listener and every connection and joins the
   * loop thread. Idempotent; callable from any thread except a request handler.
   */
  void stop();

  bool running() const;

 private:
  /** The Portus handler for every catch-all route. */
  struct Handler;
  struct Shared;
  std::shared_ptr<Shared> shared_;
  HttpServerOptions options_;
  mutable std::mutex mu_;
  std::unique_ptr<portus::LoopThread> loop_;
  std::unique_ptr<portus::HttpServer> server_;
  bool started_ = false;
  bool stopped_ = false;
};

/**
 * Blocks the calling thread until SIGINT or SIGTERM arrives (std::signal; on Windows this is
 * Ctrl+C / raise only, not console close). Returns the signal number. For main:
 * `server.start(...); waitForTerminationSignal(); server.stop();`.
 */
int waitForTerminationSignal();

}  // namespace conflux::adapters::http
