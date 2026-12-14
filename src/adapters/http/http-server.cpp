#include "adapters/http/http-server.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include "adapters/http/host-origin-guard.hpp"
#include "adapters/http/responses.hpp"
#include "adapters/js-semantics.hpp"
#include "portus/event_loop.hpp"
#include "portus/http.hpp"

namespace conflux::adapters::http {

/*
 * PORTUS_LIMITS — how Portus' HttpServer is bent into a plain request pipe, and what it still
 * decides on its own (Portus main):
 *
 * - Portus routes before any middleware and answers an unmatched request with a text 404, so a
 *   catch-all route `/{conflux_segment_0}/.../{conflux_segment_N-1}` is registered for every
 *   N in 0..MAX_PATH_SEGMENTS and every method in SERVED_METHODS. Portus drops empty segments
 *   when matching, so `//a` still reaches Conflux with its raw path. It percent-decodes every
 *   segment strictly before matching: a segment with a malformed escape or invalid UTF-8 matches
 *   no route and gets Portus' 404 text (TS: the conflux Router decided; 404 JSON or 500).
 * - RequestContext has no raw request target. `ctx.path` is the raw target up to the first '?'
 *   (still percent-encoded) and is given to parseRequestTarget, so the pathname is exact. The
 *   query only survives as Portus' parsed object `ctx.query`, which is rebuilt into
 *   UrlSearchParams (see queryOf for what is lost).
 * - Portus reads the whole body before the handler runs and only keeps it for POST / PUT /
 *   PATCH / DELETE (other methods see an empty body; TS read the body for every method but GET
 *   and HEAD). Transfer-Encoding requests get 411; Content-Length over transportBodyLimit gets a
 *   text 413 before admission.
 * - Portus adds `x-request-id` to every response and owns `content-length` / `connection`.
 */

namespace {

constexpr const char* SERVED_METHODS[] = {"GET", "HEAD", "POST", "PUT", "PATCH", "DELETE", "OPTIONS", "TRACE"};

std::string segmentParam(std::size_t i) { return "conflux_segment_" + std::to_string(i); }

std::vector<portus::RouteDef> catchAllRoutes(const portus::Handler& handler) {
  std::vector<portus::RouteDef> routes;
  for (const char* method : SERVED_METHODS) {
    std::string pattern;
    for (std::size_t depth = 0; depth <= MAX_PATH_SEGMENTS; ++depth) {
      if (depth > 0) pattern += "/{" + segmentParam(depth - 1) + "}";
      routes.emplace_back(method, pattern.empty() ? "/" : pattern, handler);
    }
  }
  return routes;
}

/**
 * Rebuilds `url.searchParams` from Portus' parsed query object, for GET / HEAD only.
 * Portus merges the body (JSON object or form) of POST / PUT / PATCH / DELETE into the same
 * object, so on those methods the query is not trusted at all and is passed on empty; no route
 * declares a query name for them (Router: query names are opt-in per route). On GET / HEAD Portus
 * keeps no body, so the object is the URL query plus the catch-all path variables, which are dropped.
 * Exact for ordinary queries (`+` and %XX decoded, invalid UTF-8 → U+FFFD, first-occurrence order,
 * `a` == `a=`). Lost: a repeated name keeps only its LAST value (Portus collapses it before
 * Conflux sees it, so the Router's duplicate check cannot fire here); names `__proto__`,
 * `constructor`, `prototype` are dropped; a raw '#' after the '?' stays in the value.
 */
UrlSearchParams queryOf(const portus::RequestContext& ctx) {
  if (ctx.method != "GET" && ctx.method != "HEAD") return UrlSearchParams();
  // `/a#x?b=1`: the '?' is inside the fragment, so URL has no query.
  if (ctx.path.find('#') != std::string::npos) return UrlSearchParams();
  std::vector<std::pair<std::string, std::string>> pairs;
  for (const auto& [name, value] : ctx.query.members()) {
    if (ctx.params.find(name) || !value.is_string()) continue;
    pairs.emplace_back(decodeUtf8Lossy(name), decodeUtf8Lossy(value.as_string()));
  }
  return UrlSearchParams(std::move(pairs));
}

portus::Reply toReply(const HttpResponse& response) {
  portus::HeaderList headers(response.headers.begin(), response.headers.end());
  return portus::Reply(response.status, response.body, std::move(headers));
}

portus::Reply internalError() {
  return toReply(HttpResponse{500, {{"content-type", "application/json; charset=utf-8"}}, stringifyJson(Json{{"error", "internal_error"}})});
}

/** res.writeHead throws (ERR_INVALID_CHAR / ERR_HTTP_INVALID_HEADER_VALUE / ERR_HTTP_INVALID_STATUS_CODE) for these. */
void checkWritable(const HttpResponse& response) {
  if (response.status < 100 || response.status > 999) throw std::range_error("Invalid status code: " + std::to_string(response.status));
  for (const auto& [name, value] : response.headers) {
    if (!portus::is_valid_header_name(name)) throw std::invalid_argument("Header name must be a valid HTTP token [\"" + name + "\"]");
    if (!portus::is_valid_header_value(value)) throw std::invalid_argument("Invalid character in header content [\"" + name + "\"]");
  }
}

volatile std::sig_atomic_t g_signal = 0;

void onTerminationSignal(int signal) { g_signal = signal; }

}  // namespace

std::string describeError(const std::exception_ptr& error) {
  if (!error) return "undefined";
  try {
    std::rethrow_exception(error);
  } catch (const std::exception& e) {
    return e.what();
  } catch (...) {
    return "unknown exception";
  }
}

struct HttpServer::Shared {
  Router router;
  config::WebAccess access;
  ServerErrorHandler onError;
  mutable std::atomic<int> inflight{0};

  void reportError(std::exception_ptr error) const {
    if (!onError) return;
    try {
      onError(std::move(error));
    } catch (...) {
      // node would crash on an onError that throws (unhandled rejection); the C++ server keeps serving.
    }
  }

  portus::Reply serve(portus::RequestContext& ctx) const {
    struct InFlight {
      std::atomic<int>& n;
      explicit InFlight(std::atomic<int>& counter) : n(counter) { ++n; }
      ~InFlight() { --n; }
      InFlight(const InFlight&) = delete;
      InFlight& operator=(const InFlight&) = delete;
    } inFlight(inflight);

    // node's HTTP/1.1 parser refuses a request without Host before any listener runs.
    if (!ctx.headers.find("host")) return portus::Reply(400);
    try {
      const Headers headers = mergeRequestHeaders(ctx.headers.all());
      if (auto refusal = admitWebRequest(headers, access)) return toReply(*refusal);
      if (ctx.body.size() > MAX_BODY_BYTES) {
        return toReply(HttpResponse{413, {{"content-type", "application/json; charset=utf-8"}}, stringifyJson(Json{{"error", "payload_too_large"}})});
      }
      const RequestTarget target = parseRequestTarget(ctx.path);
      HttpRequest request;
      request.method = ctx.method;
      request.path = target.path;
      request.query = queryOf(ctx);
      request.headers = headers;
      request.body = ctx.method == "GET" || ctx.method == "HEAD" ? std::string() : decodeUtf8Lossy(ctx.body);
      if (!ctx.remote_addr.empty()) request.remoteAddress = ctx.remote_addr;
      const HttpResponse response = router.handle(request);
      checkWritable(response);
      return toReply(response);
    } catch (...) {
      reportError(std::current_exception());
      return internalError();
    }
  }
};

HttpServer::HttpServer(Router router, config::WebAccess access, ServerErrorHandler onError, HttpServerOptions options)
    : shared_(std::make_shared<Shared>()), options_(std::move(options)) {
  shared_->router = std::move(router);
  shared_->access = std::move(access);
  shared_->onError = std::move(onError);
}

HttpServer::~HttpServer() {
  try {
    stop();
  } catch (...) {
  }
}

int HttpServer::start(int port, const std::string& host) {
  std::lock_guard<std::mutex> lock(mu_);
  if (started_) throw std::logic_error("HttpServer::start called twice");
  started_ = true;

  std::shared_ptr<const Shared> shared = shared_;
  portus::HttpServerOptions o;
  o.routes = catchAllRoutes([shared](portus::RequestContext& ctx) { return shared->serve(ctx); });
  o.log = options_.log;
  o.worker_threads = options_.workerThreads == 0 ? 1 : options_.workerThreads;
  o.max_body_bytes = options_.transportBodyLimit < MAX_BODY_BYTES + 1 ? MAX_BODY_BYTES + 1 : options_.transportBodyLimit;

  loop_ = std::make_unique<portus::LoopThread>();
  server_ = std::make_unique<portus::HttpServer>(loop_->loop(), std::move(o));
  try {
    return server_->listen(port, host);
  } catch (...) {
    server_->close();
    server_.reset();
    loop_.reset();
    stopped_ = true;
    throw;
  }
}

void HttpServer::stop() {
  std::lock_guard<std::mutex> lock(mu_);
  if (!started_ || stopped_) {
    stopped_ = true;
    return;
  }
  stopped_ = true;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(options_.stopGraceMs);
  while (shared_->inflight.load() > 0 && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  // A handler that just returned hands its reply to the loop right after; give that post a moment
  // and flush it through the loop before Portus closes the connections.
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  loop_->loop().dispatch_sync([] {});
  server_->close();
  server_.reset();
  loop_.reset();
}

bool HttpServer::running() const {
  std::lock_guard<std::mutex> lock(mu_);
  return started_ && !stopped_;
}

int waitForTerminationSignal() {
  g_signal = 0;
  std::signal(SIGINT, onTerminationSignal);
  std::signal(SIGTERM, onTerminationSignal);
  while (g_signal == 0) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  return static_cast<int>(g_signal);
}

}  // namespace conflux::adapters::http
