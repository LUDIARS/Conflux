#pragma once
/**
 * Property order of a stored JS object.
 *
 * TS records are plain objects: a record read back from the state document and updated with a
 * spread (`{ ...record, failureSummary, updatedAt }`) keeps the stored order and appends the keys
 * it did not have, so the same record type can serialise in different orders depending on its
 * history. A record type that is updated that way carries a JsKeyOrder: `from_json` captures the
 * stored order, copies keep it, and `to_json` (which writes the order of the TS creation literal)
 * then reorders to "captured keys first, new keys after". Freshly built records have an empty
 * order and serialise as their creation literal did.
 *
 * It is bookkeeping, not data: two records compare equal whatever their key orders.
 */
#include <string>
#include <vector>

#include "shared/json.hpp"

namespace conflux {

struct JsKeyOrder {
  std::vector<std::string> keys;

  bool operator==(const JsKeyOrder&) const { return true; }

  /** Remembers the member order of a stored object. */
  void capture(const Json& j) {
    keys.clear();
    if (!j.is_object()) return;
    for (auto it = j.begin(); it != j.end(); ++it) keys.push_back(it.key());
  }

  /** Puts the captured keys (those still present) first, then the rest in their current order. */
  void apply(Json& j) const {
    if (keys.empty() || !j.is_object()) return;
    Json out = Json::object();
    for (const auto& k : keys) {
      auto it = j.find(k);
      if (it != j.end()) out[k] = std::move(*it);
    }
    for (auto it = j.begin(); it != j.end(); ++it) {
      if (!out.contains(it.key())) out[it.key()] = std::move(it.value());
    }
    j = std::move(out);
  }
};

}  // namespace conflux
