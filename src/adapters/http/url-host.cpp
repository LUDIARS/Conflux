#include "adapters/http/url-host.hpp"

#include <array>
#include <cstdint>
#include <vector>

#include "adapters/js-semantics.hpp"

namespace conflux::adapters::http {

namespace {

int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool isDigit(char c) { return c >= '0' && c <= '9'; }

std::optional<std::string> parseIpv6(std::string_view in) {
  std::array<std::uint16_t, 8> address{};
  int pieceIndex = 0;
  int compress = -1;
  std::size_t p = 0;
  auto c = [&](std::size_t at) -> int { return at < in.size() ? static_cast<unsigned char>(in[at]) : -1; };
  if (c(p) == ':') {
    if (c(p + 1) != ':') return std::nullopt;
    p += 2;
    compress = ++pieceIndex;
  }
  while (c(p) != -1) {
    if (pieceIndex == 8) return std::nullopt;
    if (c(p) == ':') {
      if (compress != -1) return std::nullopt;
      ++p;
      compress = ++pieceIndex;
      continue;
    }
    unsigned value = 0;
    int length = 0;
    while (length < 4 && c(p) != -1 && hexValue(static_cast<char>(c(p))) >= 0) {
      value = value * 16 + static_cast<unsigned>(hexValue(static_cast<char>(c(p))));
      ++p, ++length;
    }
    if (c(p) == '.') {
      if (length == 0) return std::nullopt;
      p -= static_cast<std::size_t>(length);
      if (pieceIndex > 6) return std::nullopt;
      int numbersSeen = 0;
      while (c(p) != -1) {
        int ipv4Piece = -1;
        if (numbersSeen > 0) {
          if (c(p) == '.' && numbersSeen < 4) ++p;
          else return std::nullopt;
        }
        if (c(p) == -1 || !isDigit(static_cast<char>(c(p)))) return std::nullopt;
        while (c(p) != -1 && isDigit(static_cast<char>(c(p)))) {
          const int number = c(p) - '0';
          if (ipv4Piece == -1) ipv4Piece = number;
          else if (ipv4Piece == 0) return std::nullopt;
          else ipv4Piece = ipv4Piece * 10 + number;
          if (ipv4Piece > 255) return std::nullopt;
          ++p;
        }
        address[static_cast<std::size_t>(pieceIndex)] = static_cast<std::uint16_t>(address[static_cast<std::size_t>(pieceIndex)] * 0x100 + ipv4Piece);
        ++numbersSeen;
        if (numbersSeen == 2 || numbersSeen == 4) ++pieceIndex;
      }
      if (numbersSeen != 4) return std::nullopt;
      break;
    } else if (c(p) == ':') {
      ++p;
      if (c(p) == -1) return std::nullopt;
    } else if (c(p) != -1) {
      return std::nullopt;
    }
    address[static_cast<std::size_t>(pieceIndex)] = static_cast<std::uint16_t>(value);
    ++pieceIndex;
  }
  if (compress != -1) {
    int swaps = pieceIndex - compress;
    pieceIndex = 7;
    while (pieceIndex != 0 && swaps > 0) {
      std::swap(address[static_cast<std::size_t>(pieceIndex)], address[static_cast<std::size_t>(compress + swaps - 1)]);
      --pieceIndex, --swaps;
    }
  } else if (pieceIndex != 8) {
    return std::nullopt;
  }
  // Serialise: compress the first longest run (> 1) of zero pieces.
  int bestStart = -1, bestLen = 1;
  for (int i = 0; i < 8;) {
    if (address[static_cast<std::size_t>(i)] != 0) {
      ++i;
      continue;
    }
    int j = i;
    while (j < 8 && address[static_cast<std::size_t>(j)] == 0) ++j;
    if (j - i > bestLen) bestStart = i, bestLen = j - i;
    i = j;
  }
  static constexpr char HEX[] = "0123456789abcdef";
  std::string out = "[";
  bool ignore0 = false;
  for (int i = 0; i < 8; ++i) {
    if (ignore0 && address[static_cast<std::size_t>(i)] == 0) continue;
    ignore0 = false;
    if (i == bestStart) {
      out += i == 0 ? "::" : ":";
      ignore0 = true;
      continue;
    }
    std::string piece;
    unsigned v = address[static_cast<std::size_t>(i)];
    do {
      piece.insert(piece.begin(), HEX[v & 0xF]);
      v >>= 4;
    } while (v != 0);
    out += piece;
    if (i != 7) out += ":";
  }
  return out + "]";
}

/** IPv4 number; nullopt is failure. Values are clamped to 2^40 (anything that large already fails). */
std::optional<std::uint64_t> parseIpv4Number(std::string_view in) {
  if (in.empty()) return std::nullopt;
  int radix = 10;
  if (in.size() >= 2 && in[0] == '0' && (in[1] == 'x' || in[1] == 'X')) {
    radix = 16;
    in.remove_prefix(2);
  } else if (in.size() >= 2 && in[0] == '0') {
    radix = 8;
    in.remove_prefix(1);
  }
  if (in.empty()) return 0;
  std::uint64_t value = 0;
  for (char ch : in) {
    const int d = hexValue(ch);
    if (d < 0 || d >= radix) return std::nullopt;
    value = value * static_cast<std::uint64_t>(radix) + static_cast<std::uint64_t>(d);
    if (value > (1ULL << 40)) value = 1ULL << 40;
  }
  return value;
}

std::vector<std::string_view> splitDots(std::string_view s) {
  std::vector<std::string_view> parts;
  std::size_t start = 0;
  while (true) {
    const std::size_t dot = s.find('.', start);
    if (dot == std::string_view::npos) {
      parts.push_back(s.substr(start));
      return parts;
    }
    parts.push_back(s.substr(start, dot - start));
    start = dot + 1;
  }
}

bool endsInNumber(std::string_view domain) {
  auto parts = splitDots(domain);
  if (parts.back().empty()) {
    if (parts.size() == 1) return false;
    parts.pop_back();
  }
  const std::string_view last = parts.back();
  if (!last.empty()) {
    bool allDigits = true;
    for (char ch : last) allDigits = allDigits && isDigit(ch);
    if (allDigits) return true;
  }
  return parseIpv4Number(last).has_value();
}

std::optional<std::string> parseIpv4(std::string_view domain) {
  auto parts = splitDots(domain);
  if (parts.back().empty() && parts.size() > 1) parts.pop_back();
  if (parts.size() > 4) return std::nullopt;
  std::vector<std::uint64_t> numbers;
  for (auto part : parts) {
    auto n = parseIpv4Number(part);
    if (!n) return std::nullopt;
    numbers.push_back(*n);
  }
  for (std::size_t i = 0; i + 1 < numbers.size(); ++i) {
    if (numbers[i] > 255) return std::nullopt;
  }
  const std::uint64_t limit = 1ULL << (8 * (5 - numbers.size()));
  if (numbers.back() >= limit) return std::nullopt;
  std::uint64_t ipv4 = numbers.back();
  for (std::size_t i = 0; i + 1 < numbers.size(); ++i) ipv4 += numbers[i] << (8 * (3 - i));
  return std::to_string((ipv4 >> 24) & 0xFF) + "." + std::to_string((ipv4 >> 16) & 0xFF) + "." + std::to_string((ipv4 >> 8) & 0xFF) + "." +
         std::to_string(ipv4 & 0xFF);
}

bool forbiddenDomainCodePoint(unsigned char c) {
  switch (c) {
    case '#': case '%': case '/': case ':': case '<': case '>': case '?': case '@': case '[': case '\\': case ']': case '^': case '|':
      return true;
    default:
      return c <= 0x20 || c == 0x7F;
  }
}

}  // namespace

std::optional<std::string> parseSpecialHost(std::string_view input) {
  for (char ch : input) {
    if (static_cast<unsigned char>(ch) >= 0x80) return std::nullopt;
  }
  if (!input.empty() && input.front() == '[') {
    if (input.back() != ']' || input.size() < 2) return std::nullopt;
    return parseIpv6(input.substr(1, input.size() - 2));
  }
  // Percent-decoding a host with '%' could only yield a forbidden '%' or non-ASCII here.
  if (input.find('%') != std::string_view::npos) return std::nullopt;
  const std::string domain = toLowerAscii(input);
  if (domain.empty()) return std::nullopt;
  for (char ch : domain) {
    if (forbiddenDomainCodePoint(static_cast<unsigned char>(ch))) return std::nullopt;
  }
  if (endsInNumber(domain)) return parseIpv4(domain);
  return domain;
}

std::optional<HttpAuthority> parseHttpAuthority(std::string_view authority) {
  bool inBrackets = false;
  std::size_t colon = std::string_view::npos;
  for (std::size_t i = 0; i < authority.size(); ++i) {
    const char ch = authority[i];
    if (ch == '[') inBrackets = true;
    if (ch == ']') inBrackets = false;
    if (ch == ':' && !inBrackets) {
      colon = i;
      break;
    }
  }
  const std::string_view hostPart = colon == std::string_view::npos ? authority : authority.substr(0, colon);
  if (hostPart.empty()) return std::nullopt;
  HttpAuthority out;
  if (colon != std::string_view::npos) {
    const std::string_view portPart = authority.substr(colon + 1);
    if (!portPart.empty()) {
      long value = 0;
      for (char ch : portPart) {
        if (!isDigit(ch)) return std::nullopt;
        value = value * 10 + (ch - '0');
        if (value > 65535) return std::nullopt;
      }
      out.port = static_cast<int>(value);
    }
  }
  auto host = parseSpecialHost(hostPart);
  if (!host) return std::nullopt;
  out.hostname = std::move(*host);
  return out;
}

}  // namespace conflux::adapters::http
