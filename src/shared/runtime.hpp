#pragma once
#include <string>

namespace conflux {

/** Time source. Injected so rules and use cases stay deterministic under test. */
class Clock {
 public:
  virtual ~Clock() = default;
  /** UTC ISO 8601 timestamp with milliseconds (`2026-09-18T00:00:00.000Z`). */
  virtual std::string now() = 0;
};

/** Identifier source. Injected for the same reason as Clock. */
class IdGenerator {
 public:
  virtual ~IdGenerator() = default;
  virtual std::string next(const std::string& prefix) = 0;
};

class SystemClock final : public Clock {
 public:
  std::string now() override;
};

/** `<prefix>_<uuid v4>`. Thread safe. */
class UuidIds final : public IdGenerator {
 public:
  std::string next(const std::string& prefix) override;
};

/** Formats epoch milliseconds as `YYYY-MM-DDTHH:MM:SS.mmmZ` (JS Date#toISOString). */
std::string isoFromEpochMs(long long epochMs);
/** Parses the toISOString form (and tolerant variants without millis); nullopt-like -1 on failure. */
long long epochMsFromIso(const std::string& iso);

}  // namespace conflux
