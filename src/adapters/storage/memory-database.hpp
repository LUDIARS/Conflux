#pragma once
#include <map>
#include <mutex>
#include <string>

#include "shared/record-store.hpp"

namespace conflux::adapters {

/** Collection name -> rows. Every name in COLLECTION_NAMES is always present. */
using Snapshot = std::map<std::string, Json::array_t, std::less<>>;

Snapshot emptySnapshot();

/** Volatile database for tests and explicit in-memory runs. Thread safe. */
class MemoryDatabase : public Database {
 public:
  explicit MemoryDatabase(Snapshot snapshot = emptySnapshot());

  std::vector<Json> rows(std::string_view collection) const override;
  std::optional<Json> row(std::string_view collection, const std::string& id) const override;
  void putRow(std::string_view collection, const Json& row) override;

 protected:
  /** Called with the lock held after every change. In-memory: nothing to flush. */
  virtual void persist(const Snapshot& snapshot);

 private:
  const Json::array_t& coll(std::string_view name) const;

  mutable std::mutex mu_;
  Snapshot snapshot_;
};

}  // namespace conflux::adapters
