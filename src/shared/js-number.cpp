#include "shared/js-number.hpp"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <system_error>

#include "shared/text.hpp"

namespace conflux {

std::string jsNumberToString(double value) {
  if (std::isnan(value)) return "NaN";
  if (std::isinf(value)) return value > 0 ? "Infinity" : "-Infinity";
  if (value == 0) return "0";  // includes -0
  char buf[64];
  const auto res = std::to_chars(buf, buf + sizeof buf, value, std::chars_format::scientific);
  std::string sci(buf, res.ptr);
  std::string sign;
  if (sci[0] == '-') {
    sign = "-";
    sci.erase(0, 1);
  }
  const auto ePos = sci.find('e');
  std::string digits;
  for (std::size_t i = 0; i < ePos; ++i) {
    if (sci[i] != '.') digits.push_back(sci[i]);
  }
  const int exp10 = std::atoi(sci.c_str() + ePos + 1);
  const int k = static_cast<int>(digits.size());
  const int n = exp10 + 1;  // value = 0.digits * 10^n
  std::string out;
  if (k <= n && n <= 21) {
    out = digits + std::string(static_cast<std::size_t>(n - k), '0');
  } else if (0 < n && n <= 21) {
    out = digits.substr(0, static_cast<std::size_t>(n)) + "." + digits.substr(static_cast<std::size_t>(n));
  } else if (-6 < n && n <= 0) {
    out = "0." + std::string(static_cast<std::size_t>(-n), '0') + digits;
  } else {
    const int e = n - 1;
    out = digits.substr(0, 1);
    if (k > 1) out += "." + digits.substr(1);
    out += e >= 0 ? "e+" : "e-";
    out += std::to_string(e >= 0 ? e : -e);
  }
  return sign + out;
}

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

double radixValue(std::string_view digits, int radix) {
  if (digits.empty()) return std::numeric_limits<double>::quiet_NaN();
  double v = 0;
  for (char c : digits) {
    int d = -1;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'z') d = c - 'a' + 10;
    else if (c >= 'A' && c <= 'Z') d = c - 'A' + 10;
    if (d < 0 || d >= radix) return std::numeric_limits<double>::quiet_NaN();
    v = v * radix + d;
  }
  return v;
}

}  // namespace

double jsStringToNumber(std::string_view text) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const std::string s = jsTrim(text);
  if (s.empty()) return 0;
  if (s.size() >= 2 && s[0] == '0') {
    const char p = s[1];
    if (p == 'x' || p == 'X') return radixValue(std::string_view(s).substr(2), 16);
    if (p == 'o' || p == 'O') return radixValue(std::string_view(s).substr(2), 8);
    if (p == 'b' || p == 'B') return radixValue(std::string_view(s).substr(2), 2);
  }
  std::size_t i = 0;
  bool negative = false;
  if (s[i] == '+' || s[i] == '-') {
    negative = s[i] == '-';
    ++i;
  }
  const std::string_view body = std::string_view(s).substr(i);
  if (body == "Infinity") return negative ? -std::numeric_limits<double>::infinity() : std::numeric_limits<double>::infinity();

  // StrUnsignedDecimalLiteral: (digits [. digits?] | . digits) ([eE] [+-]? digits)?
  std::size_t p = 0;
  const std::size_t intStart = p;
  while (p < body.size() && isDigit(body[p])) ++p;
  const std::string_view intDigits = body.substr(intStart, p - intStart);
  std::string_view fracDigits;
  if (p < body.size() && body[p] == '.') {
    ++p;
    const std::size_t fracStart = p;
    while (p < body.size() && isDigit(body[p])) ++p;
    fracDigits = body.substr(fracStart, p - fracStart);
  }
  if (intDigits.empty() && fracDigits.empty()) return nan;
  long long exponent = 0;
  if (p < body.size() && (body[p] == 'e' || body[p] == 'E')) {
    ++p;
    bool expNegative = false;
    if (p < body.size() && (body[p] == '+' || body[p] == '-')) {
      expNegative = body[p] == '-';
      ++p;
    }
    const std::size_t expStart = p;
    while (p < body.size() && isDigit(body[p])) {
      if (exponent < 100000000) exponent = exponent * 10 + (body[p] - '0');
      ++p;
    }
    if (p == expStart) return nan;
    if (expNegative) exponent = -exponent;
  }
  if (p != body.size()) return nan;

  double value = 0;
  const auto res = std::from_chars(body.data(), body.data() + body.size(), value, std::chars_format::general);
  if (res.ec == std::errc::result_out_of_range) {
    // Overflow becomes Infinity and underflow 0, as in JS. Decide by the decimal magnitude.
    long long magnitude = 0;
    bool nonzero = false;
    for (std::size_t k = 0; k < intDigits.size(); ++k) {
      if (intDigits[k] != '0') {
        magnitude = static_cast<long long>(intDigits.size() - k) + exponent;
        nonzero = true;
        break;
      }
    }
    if (!nonzero) {
      for (std::size_t k = 0; k < fracDigits.size(); ++k) {
        if (fracDigits[k] != '0') {
          magnitude = -static_cast<long long>(k) + exponent;
          nonzero = true;
          break;
        }
      }
    }
    value = nonzero && magnitude > 0 ? std::numeric_limits<double>::infinity() : 0.0;
  } else if (res.ec != std::errc() || res.ptr != body.data() + body.size()) {
    return nan;
  }
  return negative ? -value : value;
}

double jsMathRound(double value) {
  if (!std::isfinite(value) || value == 0) return value;
  const double f = std::floor(value);
  const double r = (value - f) >= 0.5 ? f + 1 : f;
  if (r == 0 && value < 0) return -0.0;
  return r;
}

bool jsIsInteger(double value) { return std::isfinite(value) && std::trunc(value) == value; }

bool jsIsSafeInteger(double value) { return jsIsInteger(value) && std::fabs(value) <= 9007199254740991.0; }

}  // namespace conflux
