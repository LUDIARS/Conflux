#pragma once
/**
 * Result type used by every pure business rule. Rules never throw for expected rejections;
 * they return a coded error the delivery surface can show.
 */
#include <string>
#include <utility>
#include <variant>

namespace conflux {

struct DomainError {
  std::string code;
  std::string message;
};

/** Value for results that carry no data. */
using Unit = std::monostate;

template <class T>
class [[nodiscard]] Result {
 public:
  Result(T value) : v_(std::in_place_index<0>, std::move(value)) {}            // NOLINT(google-explicit-constructor)
  Result(DomainError error) : v_(std::in_place_index<1>, std::move(error)) {}  // NOLINT(google-explicit-constructor)

  bool ok() const noexcept { return v_.index() == 0; }
  explicit operator bool() const noexcept { return ok(); }

  const T& value() const& { return std::get<0>(v_); }
  T& value() & { return std::get<0>(v_); }
  T&& value() && { return std::get<0>(std::move(v_)); }
  const DomainError& error() const& { return std::get<1>(v_); }

  /** Re-types a failed result (`if (!r) return r.failure();`). */
  DomainError failure() const { return std::get<1>(v_); }

 private:
  std::variant<T, DomainError> v_;
};

inline DomainError fail(std::string code, std::string message) {
  return DomainError{std::move(code), std::move(message)};
}

}  // namespace conflux
