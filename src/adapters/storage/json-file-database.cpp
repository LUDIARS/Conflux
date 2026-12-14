#include "adapters/storage/json-file-database.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <system_error>

#ifdef _WIN32
#include <process.h>
#define CONFLUX_GETPID _getpid
#else
#include <unistd.h>
#define CONFLUX_GETPID getpid
#endif

namespace conflux::adapters {

namespace {
constexpr int FORMAT_VERSION = 1;
}

Snapshot parseStateDocument(const std::string& text, const std::string& path) {
  const Json doc = Json::parse(text);
  const auto version = doc.find("version");
  const auto collections = doc.find("collections");
  if (version == doc.end() || !version->is_number_integer() || version->get<int>() != FORMAT_VERSION || collections == doc.end() ||
      !collections->is_object()) {
    throw std::runtime_error("Conflux state " + path + " has unsupported format version " +
                             (version == doc.end() ? std::string("undefined") : version->dump()));
  }
  Snapshot snapshot = emptySnapshot();
  for (auto name : COLLECTION_NAMES) {
    auto rows = collections->find(std::string(name));
    if (rows == collections->end()) continue;
    if (!rows->is_array()) throw std::runtime_error("Conflux state " + path + ": collection " + std::string(name) + " is not an array");
    snapshot[std::string(name)] = rows->get<Json::array_t>();
  }
  return snapshot;
}

JsonFileDatabase::JsonFileDatabase(std::filesystem::path path, Snapshot snapshot)
    : MemoryDatabase(std::move(snapshot)), path_(std::move(path)) {}

std::shared_ptr<JsonFileDatabase> JsonFileDatabase::open(const std::filesystem::path& dataDir) {
  std::filesystem::create_directories(dataDir);
  auto path = dataDir / STATE_FILE;
  Snapshot snapshot = emptySnapshot();
  std::ifstream in(path, std::ios::binary);
  if (in) {
    std::ostringstream ss;
    ss << in.rdbuf();
    snapshot = parseStateDocument(ss.str(), path.string());
  }
  return std::shared_ptr<JsonFileDatabase>(new JsonFileDatabase(path, std::move(snapshot)));
}

void JsonFileDatabase::persist(const Snapshot& snapshot) {
  Json doc;
  doc["version"] = FORMAT_VERSION;
  Json collections = Json::object();
  for (auto name : COLLECTION_NAMES) collections[std::string(name)] = snapshot.at(std::string(name));
  doc["collections"] = std::move(collections);
  const std::string text = doc.dump(2) + "\n";
  auto tmp = path_;
  tmp += "." + std::to_string(CONFLUX_GETPID()) + ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("cannot write " + tmp.string());
    out << text;
    out.flush();
    if (!out) throw std::runtime_error("cannot write " + tmp.string());
  }
  std::error_code ec;
  std::filesystem::rename(tmp, path_, ec);
  if (ec) throw std::runtime_error("cannot replace " + path_.string() + ": " + ec.message());
}

}  // namespace conflux::adapters
