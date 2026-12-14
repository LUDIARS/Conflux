#pragma once
/**
 * Persistence port shared by all domains. Every record is scoped to a project so a store can
 * never hand one project's data to another project's use case.
 *
 * Records are value types with `id` and `projectCode` members and ADL `to_json`/`from_json`.
 * Stores hand out copies, so callers can never mutate stored state.
 */
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "shared/json.hpp"

namespace conflux {

template <class T>
class RecordStore {
 public:
  virtual ~RecordStore() = default;
  /** Cross-project listing; only for directory views such as the project index. */
  virtual std::vector<T> listAll() const = 0;
  virtual std::vector<T> listByProject(const std::string& projectCode) const = 0;
  virtual std::optional<T> get(const std::string& id) const = 0;
  virtual void put(const T& record) = 0;
};

/** Collection names are fixed so the stored document shape is explicit. */
inline constexpr std::array<std::string_view, 14> COLLECTION_NAMES{
    "workspaces", "tides",  "variants",   "revisions", "comments",        "ratings",     "decisions",
    "requests",   "selections", "builds", "artifacts", "playtestResults", "deployments", "signals",
};

/**
 * Untyped document store: one JSON array per collection. Implementations serialise access
 * internally and persist after every put.
 */
class Database {
 public:
  virtual ~Database() = default;
  virtual std::vector<Json> rows(std::string_view collection) const = 0;
  virtual std::optional<Json> row(std::string_view collection, const std::string& id) const = 0;
  /** Inserts or replaces the row whose `id` equals row["id"]. */
  virtual void putRow(std::string_view collection, const Json& row) = 0;
};

/** Typed view of one collection. */
template <class T>
class JsonRecordStore final : public RecordStore<T> {
 public:
  JsonRecordStore(std::shared_ptr<Database> db, std::string_view collection) : db_(std::move(db)), name_(collection) {}

  std::vector<T> listAll() const override {
    std::vector<T> out;
    for (const auto& r : db_->rows(name_)) out.push_back(r.template get<T>());
    return out;
  }
  std::vector<T> listByProject(const std::string& projectCode) const override {
    std::vector<T> out;
    for (const auto& r : db_->rows(name_)) {
      auto it = r.find("projectCode");
      if (it != r.end() && it->is_string() && it->template get<std::string>() == projectCode) out.push_back(r.template get<T>());
    }
    return out;
  }
  std::optional<T> get(const std::string& id) const override {
    auto r = db_->row(name_, id);
    if (!r) return std::nullopt;
    return r->template get<T>();
  }
  void put(const T& record) override { db_->putRow(name_, Json(record)); }

 private:
  std::shared_ptr<Database> db_;
  std::string name_;
};

template <class T>
std::shared_ptr<RecordStore<T>> collection(const std::shared_ptr<Database>& db, std::string_view name) {
  return std::make_shared<JsonRecordStore<T>>(db, name);
}

}  // namespace conflux
