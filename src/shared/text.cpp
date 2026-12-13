#include "shared/text.hpp"

namespace conflux {

namespace {

/** Decodes one code point at `i`, advancing `i`. Invalid bytes decode as themselves (one unit). */
char32_t decode(std::string_view s, std::size_t& i) {
  const auto b0 = static_cast<unsigned char>(s[i]);
  auto cont = [&](std::size_t k) -> int {
    if (i + k >= s.size()) return -1;
    const auto b = static_cast<unsigned char>(s[i + k]);
    return (b & 0xC0) == 0x80 ? (b & 0x3F) : -1;
  };
  if (b0 < 0x80) {
    i += 1;
    return b0;
  }
  if ((b0 & 0xE0) == 0xC0) {
    const int c1 = cont(1);
    if (c1 >= 0) {
      i += 2;
      return static_cast<char32_t>(((b0 & 0x1F) << 6) | c1);
    }
  } else if ((b0 & 0xF0) == 0xE0) {
    const int c1 = cont(1);
    const int c2 = c1 >= 0 ? cont(2) : -1;
    if (c2 >= 0) {
      i += 3;
      return static_cast<char32_t>(((b0 & 0x0F) << 12) | (c1 << 6) | c2);
    }
  } else if ((b0 & 0xF8) == 0xF0) {
    const int c1 = cont(1);
    const int c2 = c1 >= 0 ? cont(2) : -1;
    const int c3 = c2 >= 0 ? cont(3) : -1;
    if (c3 >= 0) {
      i += 4;
      return static_cast<char32_t>(((b0 & 0x07) << 18) | (c1 << 12) | (c2 << 6) | c3);
    }
  }
  i += 1;
  return b0;
}

std::size_t unitsOf(char32_t cp) { return cp >= 0x10000 ? 2 : 1; }

/** First UTF-16 code unit of a code point. */
char32_t leadUnit(char32_t cp) { return cp >= 0x10000 ? static_cast<char32_t>(0xD800 + ((cp - 0x10000) >> 10)) : cp; }

}  // namespace

std::size_t utf16Length(std::string_view utf8) {
  std::size_t n = 0;
  for (std::size_t i = 0; i < utf8.size();) n += unitsOf(decode(utf8, i));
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
    if (!isJsWhitespace(decode(utf8, i))) {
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
    if (isJsWhitespace(decode(utf8, i))) {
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
    const std::size_t u = unitsOf(decode(utf8, next));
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
    const char32_t ca = decode(a, i);
    const char32_t cb = decode(b, j);
    if (ca == cb) continue;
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
