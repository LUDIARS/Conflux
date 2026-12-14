#include "adapters/storage/memory-database.hpp"

#include <stdexcept>

namespace conflux::adapters {

Snapshot emptySnapshot() {
  Snapshot s;
  for (auto name : COLLECTION_NAMES) s.emplace(std::string(name), Json::array_t{});
  return s;
}

MemoryDatabase::MemoryDatabase(Snapshot snapshot) : snapshot_(std::move(snapshot)) {
  for (auto name : COLLECTION_NAMES) snapshot_.try_emplace(std::string(name));
}

const Json::array_t& MemoryDatabase::coll(std::string_view name) const {
  auto it = snapshot_.find(name);
  if (it == snapshot_.end()) throw std::logic_error("unknown collection: " + std::string(name));
  return it->second;
}

std::vector<Json> MemoryDatabase::rows(std::string_view collection) const {
  std::lock_guard lock(mu_);
  const auto& c = coll(collection);
  return {c.begin(), c.end()};
}

std::optional<Json> MemoryDatabase::row(std::string_view collection, const std::string& id) const {
  std::lock_guard lock(mu_);
  for (const auto& r : coll(collection)) {
    auto it = r.find("id");
    if (it != r.end() && it->is_string() && it->get<std::string>() == id) return r;
  }
  return std::nullopt;
}

void MemoryDatabase::putRow(std::string_view collection, const Json& row) {
  const auto id = row.at("id").get<std::string>();
  std::lock_guard lock(mu_);
  auto it = snapshot_.find(collection);
  if (it == snapshot_.end()) throw std::logic_error("unknown collection: " + std::string(collection));
  auto& rows = it->second;
  bool replaced = false;
  for (auto& r : rows) {
    auto idIt = r.find("id");
    if (idIt != r.end() && idIt->is_string() && idIt->get<std::string>() == id) {
      r = row;
      replaced = true;
      break;
    }
  }
  if (!replaced) rows.push_back(row);
  persist(snapshot_);
}

void MemoryDatabase::persist(const Snapshot&) {}

}  // namespace conflux::adapters
