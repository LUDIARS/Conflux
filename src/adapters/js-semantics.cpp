#include "adapters/js-semantics.hpp"

#include "shared/text.hpp"

namespace conflux::adapters {

std::string toLowerAscii(std::string_view text) {
  std::string out(text);
  for (auto& c : out) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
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

int digitValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'z') return c - 'a' + 10;
  if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
  return 99;
}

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
