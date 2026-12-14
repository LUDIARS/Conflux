#pragma once
/**
 * `Record<string, T>` with JavaScript property order.
 *
 * A JS object enumerates array-index keys ("0", "1", ... up to 2^32 - 2) in ascending numeric
 * order first, then every other key in insertion order. Business output that iterates a record
 * (`Object.entries`, `JSON.stringify`) depends on that order, so a sorted `std::map` would change
 * summaries and the stored document's shape. Lookups are linear; records here are small.
 */
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "shared/json.hpp"

namespace conflux {

/** True for canonical array-index property names. */
inline bool isJsArrayIndex(std::string_view key) {
  if (key.empty() || key.size() > 10) return false;
  if (key.size() > 1 && key[0] == '0') return false;
  std::uint64_t v = 0;
  for (char c : key) {
    if (c < '0' || c > '9') return false;
    v = v * 10 + static_cast<std::uint64_t>(c - '0');
  }
  return v <= 4294967294ULL;
}

template <class T>
class JsRecord {
 public:
  using Entry = std::pair<std::string, T>;
  using const_iterator = typename std::vector<Entry>::const_iterator;

  JsRecord() = default;
  JsRecord(std::initializer_list<Entry> entries) {
    for (const auto& e : entries) set(e.first, e.second);
  }

  const T* get(std::string_view key) const {
    for (const auto& e : entries_) {
      if (e.first == key) return &e.second;
    }
    return nullptr;
  }
  bool has(std::string_view key) const { return get(key) != nullptr; }

  /** `record[key] = value`: replaces in place, or inserts where JS would enumerate it. */
  void set(const std::string& key, T value) {
    for (auto& e : entries_) {
      if (e.first == key) {
        e.second = std::move(value);
        return;
      }
    }
    if (isJsArrayIndex(key)) {
      const auto n = std::stoull(key);
      auto it = entries_.begin();
      while (it != entries_.end() && isJsArrayIndex(it->first) && std::stoull(it->first) < n) ++it;
      entries_.insert(it, Entry{key, std::move(value)});
    } else {
      entries_.push_back(Entry{key, std::move(value)});
    }
  }

  std::vector<std::string> keys() const {
    std::vector<std::string> out;
    out.reserve(entries_.size());
    for (const auto& e : entries_) out.push_back(e.first);
    return out;
  }

  std::size_t size() const noexcept { return entries_.size(); }
  bool empty() const noexcept { return entries_.empty(); }
  const_iterator begin() const noexcept { return entries_.begin(); }
  const_iterator end() const noexcept { return entries_.end(); }

  friend bool operator==(const JsRecord& a, const JsRecord& b) { return a.entries_ == b.entries_; }

 private:
  std::vector<Entry> entries_;
};

template <class T>
void to_json(Json& j, const JsRecord<T>& record) {
  j = Json::object();
  for (const auto& [key, value] : record) {
    if constexpr (std::is_same_v<T, double>) {
      j[key] = jsonNumber(value);
    } else {
      j[key] = value;
    }
  }
}

template <class T>
void from_json(const Json& j, JsRecord<T>& record) {
  if (!j.is_object()) throw std::runtime_error("object expected: " + j.dump());
  record = JsRecord<T>{};
  for (auto it = j.begin(); it != j.end(); ++it) record.set(it.key(), it.value().template get<T>());
}

}  // namespace conflux
