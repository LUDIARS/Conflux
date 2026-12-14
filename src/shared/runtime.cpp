#include "shared/runtime.hpp"

#include <charconv>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <random>

namespace conflux {

namespace {

// Days from civil (Howard Hinnant's algorithm), proleptic Gregorian, UTC.
long long daysFromCivil(long long y, unsigned m, unsigned d) {
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<long long>(doe) - 719468;
}

void civilFromDays(long long z, long long& y, unsigned& m, unsigned& d) {
  z += 719468;
  const long long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = static_cast<long long>(yoe) + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y += m <= 2;
}

}  // namespace

std::string isoFromEpochMs(long long epochMs) {
  long long days = epochMs >= 0 ? epochMs / 86400000 : (epochMs - 86399999) / 86400000;
  long long msOfDay = epochMs - days * 86400000;
  long long y;
  unsigned m, d;
  civilFromDays(days, y, m, d);
  const int hh = static_cast<int>(msOfDay / 3600000);
  const int mi = static_cast<int>(msOfDay / 60000 % 60);
  const int ss = static_cast<int>(msOfDay / 1000 % 60);
  const int ms = static_cast<int>(msOfDay % 1000);
  char buf[40];
  std::snprintf(buf, sizeof buf, "%04lld-%02u-%02uT%02d:%02d:%02d.%03dZ", y, m, d, hh, mi, ss, ms);
  return buf;
}

long long epochMsFromIso(const std::string& iso) {
  // `YYYY-MM-DDTHH:MM:SS[.fff…][Z]`, the toISOString form (year may carry a sign).
  const char* p = iso.data();
  const char* const end = p + iso.size();
  auto number = [&](auto& out) {
    const auto r = std::from_chars(p, end, out);
    if (r.ec != std::errc{} || r.ptr == p) return false;
    p = r.ptr;
    return true;
  };
  auto expect = [&](char c) {
    if (p == end || *p != c) return false;
    ++p;
    return true;
  };
  long long y = 0;
  unsigned mo = 0, d = 0, h = 0, mi = 0, s = 0, ms = 0;
  if (p != end && *p == '+') ++p;
  if (!(number(y) && expect('-') && number(mo) && expect('-') && number(d) && expect('T') && number(h) && expect(':') && number(mi) &&
        expect(':') && number(s))) {
    return -1;
  }
  if (p != end && *p == '.') {
    ++p;
    unsigned scale = 100;
    while (p != end && *p >= '0' && *p <= '9') {
      ms += static_cast<unsigned>(*p - '0') * scale;
      scale /= 10;
      ++p;
    }
  }
  if (p != end && !(*p == 'Z' && p + 1 == end)) return -1;
  if (mo < 1 || mo > 12 || d < 1 || d > 31) return -1;
  return daysFromCivil(y, mo, d) * 86400000LL + h * 3600000LL + mi * 60000LL + s * 1000LL + ms;
}

std::string SystemClock::now() {
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  return isoFromEpochMs(static_cast<long long>(ms));
}

std::string UuidIds::next(const std::string& prefix) {
  static std::mutex mu;
  static std::mt19937_64 rng{std::random_device{}() ^ (static_cast<unsigned long long>(std::random_device{}()) << 32)};
  unsigned char b[16];
  {
    std::lock_guard lock(mu);
    for (int i = 0; i < 16; i += 8) {
      const auto r = rng();
      for (int k = 0; k < 8; ++k) b[i + k] = static_cast<unsigned char>(r >> (k * 8));
    }
  }
  b[6] = static_cast<unsigned char>((b[6] & 0x0F) | 0x40);
  b[8] = static_cast<unsigned char>((b[8] & 0x3F) | 0x80);
  char out[37];
  std::snprintf(out, sizeof out, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", b[0], b[1], b[2], b[3], b[4], b[5],
                b[6], b[7], b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
  return prefix + "_" + out;
}

}  // namespace conflux
