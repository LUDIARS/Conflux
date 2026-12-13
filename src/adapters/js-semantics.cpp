#include "adapters/js-semantics.hpp"

#include <charconv>
#include <cmath>
#include <limits>

namespace conflux::adapters {

void appendUtf8(std::string& out, char32_t cp) {
  if (cp < 0x80) {
    out.push_back(static_cast<char>(cp));
  } else if (cp < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

char32_t nextCodePoint(std::string_view s, std::size_t& i) {
  const auto b0 = static_cast<unsigned char>(s[i]);
  std::size_t n = 0;
  char32_t cp = 0;
  char32_t min = 0;
  if (b0 < 0x80) {
    ++i;
    return b0;
  } else if (b0 >= 0xC2 && b0 <= 0xDF) {
    n = 1, cp = b0 & 0x1F, min = 0x80;
  } else if (b0 >= 0xE0 && b0 <= 0xEF) {
    n = 2, cp = b0 & 0x0F, min = 0x800;
  } else if (b0 >= 0xF0 && b0 <= 0xF4) {
    n = 3, cp = b0 & 0x07, min = 0x10000;
  } else {
    ++i;
    return 0xFFFD;
  }
  if (i + n >= s.size()) {
    ++i;
    return 0xFFFD;
  }
  for (std::size_t k = 1; k <= n; ++k) {
    const auto b = static_cast<unsigned char>(s[i + k]);
    if ((b & 0xC0) != 0x80) {
      ++i;
      return 0xFFFD;
    }
    cp = (cp << 6) | (b & 0x3F);
  }
  if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
    ++i;
    return 0xFFFD;
  }
  i += n + 1;
  return cp;
}

bool isJsWhitespace(char32_t cp) {
  switch (cp) {
    case 0x09: case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x20: case 0xA0: case 0x1680:
    case 0x2028: case 0x2029: case 0x202F: case 0x205F: case 0x3000: case 0xFEFF:
      return true;
    default:
      return cp >= 0x2000 && cp <= 0x200A;
  }
}

std::string jsTrim(std::string_view text) {
  std::size_t begin = 0;
  while (begin < text.size()) {
    std::size_t next = begin;
    if (!isJsWhitespace(nextCodePoint(text, next))) break;
    begin = next;
  }
  std::size_t end = begin;
  std::size_t i = begin;
  while (i < text.size()) {
    if (!isJsWhitespace(nextCodePoint(text, i))) end = i;
  }
  return std::string(text.substr(begin, end - begin));
}

std::string toLowerAscii(std::string_view text) {
  std::string out(text);
  for (auto& c : out) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
}

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

int digitValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'z') return c - 'a' + 10;
  if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
  return 99;
}

double radixInteger(std::string_view digits, int radix) {
  if (digits.empty()) return std::numeric_limits<double>::quiet_NaN();
  double value = 0;
  for (char c : digits) {
    const int d = digitValue(c);
    if (d >= radix) return std::numeric_limits<double>::quiet_NaN();
    value = value * radix + d;
  }
  return value;
}

}  // namespace

double jsStringToNumber(std::string_view raw) {
  const std::string text = jsTrim(raw);
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (text.empty()) return 0;
  if (text.size() > 2 && text[0] == '0') {
    const char p = text[1];
    if (p == 'x' || p == 'X') return radixInteger(std::string_view(text).substr(2), 16);
    if (p == 'o' || p == 'O') return radixInteger(std::string_view(text).substr(2), 8);
    if (p == 'b' || p == 'B') return radixInteger(std::string_view(text).substr(2), 2);
  }
  std::size_t i = 0;
  bool negative = false;
  if (text[i] == '+' || text[i] == '-') negative = text[i++] == '-';
  const std::string_view rest = std::string_view(text).substr(i);
  if (rest == "Infinity") return negative ? -std::numeric_limits<double>::infinity() : std::numeric_limits<double>::infinity();
  std::string intPart, fracPart, expPart;
  while (i < text.size() && isDigit(text[i])) intPart += text[i++];
  if (i < text.size() && text[i] == '.') {
    ++i;
    while (i < text.size() && isDigit(text[i])) fracPart += text[i++];
  }
  if (intPart.empty() && fracPart.empty()) return nan;
  if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
    ++i;
    if (i < text.size() && (text[i] == '+' || text[i] == '-')) expPart += text[i++];
    std::size_t digits = 0;
    while (i < text.size() && isDigit(text[i])) expPart += text[i++], ++digits;
    if (digits == 0) return nan;
  }
  if (i != text.size()) return nan;
  std::string normal = (intPart.empty() ? "0" : intPart) + "." + (fracPart.empty() ? "0" : fracPart);
  if (!expPart.empty()) normal += "e" + expPart;
  double value = 0;
  const auto res = std::from_chars(normal.data(), normal.data() + normal.size(), value);
  if (res.ec == std::errc::result_out_of_range) {
    // Overflow to Infinity, underflow to 0, as Number() does.
    value = (!expPart.empty() && expPart[0] == '-') ? 0.0 : std::numeric_limits<double>::infinity();
  } else if (res.ec != std::errc()) {
    return nan;
  }
  return negative ? -value : value;
}

std::size_t utf16Length(std::string_view utf8) {
  std::size_t units = 0;
  std::size_t i = 0;
  while (i < utf8.size()) units += nextCodePoint(utf8, i) >= 0x10000 ? 2 : 1;
  return units;
}

std::string utf16Prefix(std::string_view utf8, std::size_t units) {
  std::size_t used = 0;
  std::size_t i = 0;
  while (i < utf8.size()) {
    std::size_t next = i;
    const std::size_t width = nextCodePoint(utf8, next) >= 0x10000 ? 2 : 1;
    if (used + width > units) break;
    used += width;
    i = next;
  }
  return std::string(utf8.substr(0, i));
}

std::string decodeUtf8Lossy(std::string_view bytes, bool stripBom) {
  std::string out;
  out.reserve(bytes.size());
  std::size_t needed = 0, seen = 0;
  unsigned lower = 0x80, upper = 0xBF;
  char32_t cp = 0;
  std::size_t start = 0;
  if (stripBom && bytes.size() >= 3 && bytes.substr(0, 3) == "\xEF\xBB\xBF") start = 3;
  for (std::size_t i = start; i < bytes.size(); ++i) {
    const auto b = static_cast<unsigned char>(bytes[i]);
    if (needed == 0) {
      if (b <= 0x7F) {
        out.push_back(static_cast<char>(b));
      } else if (b >= 0xC2 && b <= 0xDF) {
        needed = 1, cp = b & 0x1F;
      } else if (b >= 0xE0 && b <= 0xEF) {
        if (b == 0xE0) lower = 0xA0;
        if (b == 0xED) upper = 0x9F;
        needed = 2, cp = b & 0x0F;
      } else if (b >= 0xF0 && b <= 0xF4) {
        if (b == 0xF0) lower = 0x90;
        if (b == 0xF4) upper = 0x8F;
        needed = 3, cp = b & 0x07;
      } else {
        appendUtf8(out, 0xFFFD);
      }
      continue;
    }
    if (b < lower || b > upper) {
      cp = 0, needed = 0, seen = 0, lower = 0x80, upper = 0xBF;
      appendUtf8(out, 0xFFFD);
      --i;  // reprocess this byte
      continue;
    }
    lower = 0x80, upper = 0xBF;
    cp = (cp << 6) | (b & 0x3F);
    if (++seen == needed) {
      appendUtf8(out, cp);
      cp = 0, needed = 0, seen = 0;
    }
  }
  if (needed != 0) appendUtf8(out, 0xFFFD);
  return out;
}

std::string encodeURIComponent(std::string_view utf8) {
  static constexpr char HEX[] = "0123456789ABCDEF";
  std::string out;
  for (char ch : utf8) {
    const auto c = static_cast<unsigned char>(ch);
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '!' ||
        c == '~' || c == '*' || c == '\'' || c == '(' || c == ')') {
      out.push_back(static_cast<char>(c));
    } else {
      out.push_back('%');
      out.push_back(HEX[c >> 4]);
      out.push_back(HEX[c & 0x0F]);
    }
  }
  return out;
}

namespace {

int hexByte(std::string_view text, std::size_t at) {
  if (at + 2 >= text.size()) return -1;
  if (text[at] != '%') return -1;
  const int hi = digitValue(text[at + 1]);
  const int lo = digitValue(text[at + 2]);
  if (hi >= 16 || lo >= 16) return -1;
  return hi * 16 + lo;
}

}  // namespace

std::string decodeURIComponent(std::string_view text) {
  std::string out;
  std::size_t i = 0;
  while (i < text.size()) {
    if (text[i] != '%') {
      out.push_back(text[i++]);
      continue;
    }
    const int b0 = hexByte(text, i);
    if (b0 < 0) throw UriError();
    i += 3;
    if (b0 < 0x80) {
      out.push_back(static_cast<char>(b0));
      continue;
    }
    std::size_t n = 0;
    char32_t cp = 0;
    if ((b0 & 0xE0) == 0xC0) n = 2, cp = static_cast<char32_t>(b0 & 0x1F);
    else if ((b0 & 0xF0) == 0xE0) n = 3, cp = static_cast<char32_t>(b0 & 0x0F);
    else if ((b0 & 0xF8) == 0xF0) n = 4, cp = static_cast<char32_t>(b0 & 0x07);
    else throw UriError();
    for (std::size_t k = 1; k < n; ++k) {
      const int b = hexByte(text, i);
      if (b < 0 || (b & 0xC0) != 0x80) throw UriError();
      cp = (cp << 6) | static_cast<char32_t>(b & 0x3F);
      i += 3;
    }
    const char32_t min = n == 2 ? 0x80 : n == 3 ? 0x800 : 0x10000;
    if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) throw UriError();
    appendUtf8(out, cp);
  }
  return out;
}

}  // namespace conflux::adapters
