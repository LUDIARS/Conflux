#pragma once
/**
 * JSON vocabulary shared by every layer.
 *
 * `Json` keeps insertion order so documents read back in the order they were written, as the
 * TypeScript implementation's JSON.stringify did. Optional members follow the TS rule
 * "absent, never null": `putOpt` omits an empty optional and `getOpt` treats a missing or null
 * member as absent.
 */
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace conflux {

using Json = nlohmann::ordered_json;

/** JS numbers are doubles; integral values are written without a fraction (4, not 4.0). */
inline Json jsonNumber(double value) {
  if (std::isfinite(value) && std::floor(value) == value && std::fabs(value) < 9007199254740992.0) {
    return Json(static_cast<std::int64_t>(value));
  }
  return Json(value);
}

/** Reads a required member, throwing a descriptive error when it is missing. */
template <class T>
void getReq(const Json& j, const char* key, T& out) {
  auto it = j.find(key);
  if (it == j.end() || it->is_null()) throw std::runtime_error(std::string("missing field: ") + key);
  it->get_to(out);
}

template <class T>
void getOpt(const Json& j, const char* key, std::optional<T>& out) {
  auto it = j.find(key);
  if (it == j.end() || it->is_null()) {
    out.reset();
  } else {
    out = it->template get<T>();
  }
}

template <class T>
void putOpt(Json& j, const char* key, const std::optional<T>& value) {
  if (value) j[key] = *value;
}

/** Optional double written through jsonNumber. */
inline void putOptNumber(Json& j, const char* key, const std::optional<double>& value) {
  if (value) j[key] = jsonNumber(*value);
}

/** String union (`'a' | 'b'`) <-> enum class. Defined once per enum with CONFLUX_ENUM_STRINGS. */
template <class E>
struct EnumStrings;  // specialised by CONFLUX_ENUM_STRINGS

template <class E>
std::string_view toString(E value) {
  for (const auto& [v, s] : EnumStrings<E>::table()) {
    if (v == value) return s;
  }
  throw std::logic_error("enum value without a string");
}

template <class E>
std::optional<E> parseEnum(std::string_view text) {
  for (const auto& [v, s] : EnumStrings<E>::table()) {
    if (s == text) return v;
  }
  return std::nullopt;
}

}  // namespace conflux

/**
 * Declares the string spelling of an enum class and its JSON conversion. Use at global scope
 * after the enum, e.g.
 *   CONFLUX_ENUM_STRINGS(conflux::evolution_streams::TideStatus,
 *       {conflux::evolution_streams::TideStatus::Open, "open"}, ...)
 */
#define CONFLUX_ENUM_STRINGS(EnumType, ...)                                                       \
  template <>                                                                                     \
  struct conflux::EnumStrings<EnumType> {                                                         \
    static const std::vector<std::pair<EnumType, std::string_view>>& table() {                    \
      static const std::vector<std::pair<EnumType, std::string_view>> t{__VA_ARGS__};             \
      return t;                                                                                   \
    }                                                                                             \
  };                                                                                              \
  namespace nlohmann {                                                                            \
  template <>                                                                                     \
  struct adl_serializer<EnumType> {                                                               \
    template <class BasicJson>                                                                    \
    static void to_json(BasicJson& j, const EnumType& v) {                                        \
      j = std::string(conflux::toString(v));                                                      \
    }                                                                                             \
    template <class BasicJson>                                                                    \
    static void from_json(const BasicJson& j, EnumType& v) {                                      \
      auto parsed = conflux::parseEnum<EnumType>(j.template get<std::string>());                  \
      if (!parsed) throw std::runtime_error("unknown " #EnumType ": " + j.dump());                \
      v = *parsed;                                                                                \
    }                                                                                             \
  };                                                                                              \
  }
