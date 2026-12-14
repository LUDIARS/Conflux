/**
 * Composition root. Started only by Excubitor from the Conflux checkout
 * (`excubitor.catalog.yaml`); the catalog owns the port and data directory.
 */
#include <exception>
#include <iostream>
#include <memory>
#include <string>

#include "adapters/cc/cc-build-trigger-gateway.hpp"
#include "adapters/cc/cc-harness-gateway.hpp"
#include "adapters/cc/cc-http-client.hpp"
#include "adapters/cc/cc-identity-gateway.hpp"
#include "adapters/cc/cc-management-events-gateway.hpp"
#include "adapters/cc/cc-project-registry.hpp"
#include "adapters/cc/cc-spawn-gateway.hpp"
#include "adapters/cc/portus-cc-transport.hpp"
#include "adapters/compose.hpp"
#include "adapters/config/load-config.hpp"
#include "adapters/deploy/unconfigured-deploy-gateway.hpp"
#include "adapters/http/create-app.hpp"
#include "adapters/http/health.hpp"
#include "adapters/http/http-server.hpp"
#include "adapters/storage/json-file-database.hpp"
#include "cc-management-feed/application/signal-delivery-loop.hpp"
#include "shared/runtime.hpp"

#ifdef _WIN32
#include <cwchar>

#include <windows.h>
#else
extern char** environ;  // NOLINT(readability-redundant-declaration): POSIX, not declared by every libc header
#endif

namespace {

using namespace conflux;
using namespace conflux::adapters;

void addEntry(config::Env& env, const std::string& entry) {
  // Skip the first character so Windows' per-drive "=C:=C:\\" entries keep their name.
  const auto eq = entry.find('=', 1);
  if (eq == std::string::npos) return;
  env.emplace(entry.substr(0, eq), entry.substr(eq + 1));
}

/** `process.env` as a map of UTF-8 strings. */
config::Env processEnv() {
  config::Env env;
#ifdef _WIN32
  wchar_t* block = GetEnvironmentStringsW();
  if (block == nullptr) return env;
  for (const wchar_t* p = block; *p != L'\0'; p += wcslen(p) + 1) {
    const int wlen = static_cast<int>(wcslen(p));
    const int len = WideCharToMultiByte(CP_UTF8, 0, p, wlen, nullptr, 0, nullptr, nullptr);
    std::string entry(static_cast<std::size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, p, wlen, entry.data(), len, nullptr, nullptr);
    addEntry(env, entry);
  }
  FreeEnvironmentStringsW(block);
  // Windows variable names are case-insensitive, as process.env reads them there.
  config::Env upper;
  for (const auto& [name, value] : env) {
    std::string key = name;
    for (char& c : key) {
      if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    if (key != name && env.find(key) == env.end()) upper.emplace(key, value);
  }
  env.insert(upper.begin(), upper.end());
#else
  for (char** p = environ; p != nullptr && *p != nullptr; ++p) addEntry(env, *p);
#endif
  return env;
}

std::string messageOf(const std::exception_ptr& error) { return http::describeError(error); }

int run() {
  const config::ConfluxConfig config = config::loadConfig(processEnv());
  const auto db = JsonFileDatabase::open(config.dataDir);
  const auto client = std::make_shared<const cc::CcHttpClient>(config.ccBaseUrl, std::make_shared<cc::PortusCcTransport>(), config.ccTimeoutMs);
  Gateways gateways;
  gateways.registry = std::make_shared<cc::HttpCcProjectRegistry>(client);
  gateways.harness = std::make_shared<cc::HttpCcHarnessGateway>(client);
  gateways.spawner = std::make_shared<cc::HttpCcSpawnGateway>(client, cc::SpawnRoutes{config.ccSpawnPath, config.ccSpawnLookupPath});
  gateways.buildTrigger = std::make_shared<cc::HttpCcBuildTriggerGateway>(client, config.ccBuildPath);
  gateways.identity = std::make_shared<cc::HttpCcIdentityGateway>(client, config.ccIdentityPath);
  gateways.deployTarget = std::make_shared<UnconfiguredDeployGateway>();
  gateways.managementEvents = std::make_shared<cc::HttpCcManagementEventsGateway>(client, config.ccManagementEventsPath);
  const auto clock = std::make_shared<SystemClock>();
  const http::AppDeps deps = composeDeps(db, gateways, Runtime{clock, std::make_shared<UuidIds>(), config.hookToken, config.mode});

  http::Router router = http::createApp(deps);
  http::registerHealthRoute(router, http::describeHealth(config, clock->now()));
  http::HttpServer server(std::move(router), config.access, [](std::exception_ptr error) {
    std::cerr << "[conflux] request failed: " << messageOf(error) << "\n" << std::flush;
  });
  auto delivery = cc_management_feed::startSignalDelivery(deps, [](std::exception_ptr error) {
    std::cerr << "[conflux] management signal delivery failed: " << messageOf(error) << "\n" << std::flush;
  });
  try {
    server.start(config.port, config.host);
  } catch (...) {
    delivery->stop();
    throw;
  }
  std::cerr << "[conflux] listening on http://" << config.host << ":" << config.port << "\n" << std::flush;

  http::waitForTerminationSignal();
  delivery->stop();
  server.stop();
  return 0;
}

}  // namespace

int main() {
  try {
    return run();
  } catch (...) {
    std::cerr << "[conflux] startup failed: " << messageOf(std::current_exception()) << "\n" << std::flush;
    return 1;
  }
}
