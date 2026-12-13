#pragma once
/**
 * JavaScript string / number semantics the TypeScript adapters relied on implicitly
 * (String#trim, Number(), UTF-16 lengths, TextDecoder, encode/decodeURIComponent).
 * Strings are UTF-8 byte strings; helpers that take UTF-8 assume it is well formed unless
 * stated otherwise.
 */
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

namespace conflux::adapters {

/** String#trim: strips JS WhiteSpace and LineTerminator code points (incl. U+00A0, U+3000, U+FEFF). */
std::string jsTrim(std::string_view text);

/** True when the code point is JS `\s` (WhiteSpace or LineTerminator). */
bool isJsWhitespace(char32_t cp);

/** Number(text): decimal / Infinity / 0x / 0o / 0b forms after trimming; "" is 0; anything else NaN. */
double jsStringToNumber(std::string_view text);

/** ASCII-only lower-casing (bytes >= 0x80 unchanged). */
std::string toLowerAscii(std::string_view text);

/** String#length of the UTF-8 text (UTF-16 code units). */
std::size_t utf16Length(std::string_view utf8);

/**
 * String#slice(0, units) in UTF-16 code units. A supplementary character that would be cut in
 * half is dropped whole (JS would keep a lone surrogate, which UTF-8 cannot carry).
 */
std::string utf16Prefix(std::string_view utf8, std::size_t units);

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

/** Appends the UTF-8 encoding of a code point. */
void appendUtf8(std::string& out, char32_t cp);

/** Decodes one UTF-8 code point at `i` (advancing it). Invalid bytes yield U+FFFD and advance by one. */
char32_t nextCodePoint(std::string_view utf8, std::size_t& i);

}  // namespace conflux::adapters
