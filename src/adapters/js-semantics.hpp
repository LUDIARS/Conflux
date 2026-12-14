#pragma once
/**
 * JavaScript platform semantics that only the adapters need: what Node / the WHATWG URL and
 * Encoding standards did at the HTTP, Cc and config boundaries (TextDecoder,
 * encode/decodeURIComponent, ASCII case folding of schemes, hosts and header names).
 * String#trim, Number(), UTF-16 lengths and UTF-8 code point decoding are shared with the
 * domain and live in shared/text.hpp and shared/js-number.hpp.
 */
#include <stdexcept>
#include <string>
#include <string_view>

namespace conflux::adapters {

/** ASCII-only lower-casing (bytes >= 0x80 unchanged). */
std::string toLowerAscii(std::string_view text);

/** WHATWG UTF-8 decode: invalid sequences become U+FFFD (Buffer#toString('utf8') / TextDecoder). */
std::string decodeUtf8Lossy(std::string_view bytes, bool stripBom = false);

/** encodeURIComponent: keeps A-Z a-z 0-9 - _ . ! ~ * ' ( ), %XX (upper case) for every other byte. */
std::string encodeURIComponent(std::string_view utf8);

/** decodeURIComponent. Malformed escapes or invalid UTF-8 sequences throw UriError (JS URIError). */
class UriError : public std::runtime_error {
 public:
  UriError() : std::runtime_error("URI malformed") {}
};
std::string decodeURIComponent(std::string_view text);

}  // namespace conflux::adapters
