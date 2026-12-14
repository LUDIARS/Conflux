#include "shared/text.hpp"

namespace conflux {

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

namespace {

std::size_t unitsOf(char32_t cp) { return cp >= 0x10000 ? 2 : 1; }

/** First UTF-16 code unit of a code point. */
char32_t leadUnit(char32_t cp) { return cp >= 0x10000 ? static_cast<char32_t>(0xD800 + ((cp - 0x10000) >> 10)) : cp; }

}  // namespace

std::size_t utf16Length(std::string_view utf8) {
  std::size_t n = 0;
  for (std::size_t i = 0; i < utf8.size();) n += unitsOf(nextCodePoint(utf8, i));
  return n;
}

bool isJsWhitespace(char32_t c) {
  switch (c) {
    case 0x09: case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x20: case 0xA0: case 0x1680:
    case 0x2028: case 0x2029: case 0x202F: case 0x205F: case 0x3000: case 0xFEFF:
      return true;
    default:
      return c >= 0x2000 && c <= 0x200A;
  }
}

std::string jsTrim(std::string_view utf8) {
  std::size_t begin = utf8.size();
  std::size_t end = 0;
  for (std::size_t i = 0; i < utf8.size();) {
    const std::size_t start = i;
    if (!isJsWhitespace(nextCodePoint(utf8, i))) {
      if (begin == utf8.size()) begin = start;
      end = i;
    }
  }
  if (begin >= end) return {};
  return std::string(utf8.substr(begin, end - begin));
}

std::string collapseJsWhitespace(std::string_view utf8) {
  std::string out;
  out.reserve(utf8.size());
  bool inSpace = false;
  for (std::size_t i = 0; i < utf8.size();) {
    const std::size_t start = i;
    if (isJsWhitespace(nextCodePoint(utf8, i))) {
      if (!inSpace) out.push_back(' ');
      inSpace = true;
    } else {
      out.append(utf8.substr(start, i - start));
      inSpace = false;
    }
  }
  return out;
}

std::string utf16Prefix(std::string_view utf8, std::size_t maxUnits) {
  std::size_t units = 0;
  std::size_t i = 0;
  while (i < utf8.size()) {
    std::size_t next = i;
    const std::size_t u = unitsOf(nextCodePoint(utf8, next));
    if (units + u > maxUnits) break;
    units += u;
    i = next;
  }
  return std::string(utf8.substr(0, i));
}

int utf16Compare(std::string_view a, std::string_view b) {
  std::size_t i = 0;
  std::size_t j = 0;
  while (i < a.size() && j < b.size()) {
    const std::size_t ai = i;
    const std::size_t bj = j;
    const char32_t ca = nextCodePoint(a, i);
    const char32_t cb = nextCodePoint(b, j);
    if (ca == cb) {
      // U+FFFD may stand for different invalid bytes: keep unequal strings unequal.
      const int raw = a.substr(ai, i - ai).compare(b.substr(bj, j - bj));
      if (raw != 0) return raw < 0 ? -1 : 1;
      continue;
    }
    const char32_t la = leadUnit(ca);
    const char32_t lb = leadUnit(cb);
    if (la != lb) return la < lb ? -1 : 1;
    return ca < cb ? -1 : 1;  // same lead surrogate: trail units order like the code points
  }
  if (i < a.size()) return 1;
  if (j < b.size()) return -1;
  return 0;
}

std::string repeatString(std::string_view s, std::size_t count) {
  std::string out;
  out.reserve(s.size() * count);
  for (std::size_t k = 0; k < count; ++k) out.append(s);
  return out;
}

}  // namespace conflux
