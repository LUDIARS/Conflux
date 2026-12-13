#pragma once
/**
 * WHATWG URLSearchParams (application/x-www-form-urlencoded), as the TS adapters used it for
 * `req.query`, form bodies and link building. No TS counterpart file: in TS it was built in.
 */
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace conflux::adapters::http {

class UrlSearchParams {
 public:
  UrlSearchParams() = default;
  /** `new URLSearchParams(text)`: a leading '?' is ignored, '+' is a space, %XX is decoded, invalid UTF-8 becomes U+FFFD. */
  explicit UrlSearchParams(std::string_view text);
  /** `new URLSearchParams({ ... })` (pairs in the given order). */
  explicit UrlSearchParams(std::vector<std::pair<std::string, std::string>> pairs);

  /** First value for the name (`get`); nullopt is JS null. */
  std::optional<std::string> get(std::string_view name) const;
  std::vector<std::string> getAll(std::string_view name) const;
  bool has(std::string_view name) const;
  /** Replaces the first entry with the name and drops the rest, or appends. */
  void set(const std::string& name, const std::string& value);
  void append(const std::string& name, const std::string& value);
  void remove(std::string_view name);
  /** Serialisation (`toString()`): space as '+', unreserved `*-._` and alphanumerics kept, %XX upper case. */
  std::string toString() const;
  const std::vector<std::pair<std::string, std::string>>& entries() const { return list_; }
  bool empty() const { return list_.empty(); }

 private:
  std::vector<std::pair<std::string, std::string>> list_;
};

/** Byte-level form encoding of one name or value (the serializer used by toString). */
std::string formUrlEncode(std::string_view text);

}  // namespace conflux::adapters::http
