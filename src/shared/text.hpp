#pragma once
/**
 * JavaScript string semantics over UTF-8 `std::string`.
 *
 * The TypeScript implementation measured and compared strings as UTF-16 (`.length`, `.slice`,
 * `<`, `Array#sort`) and trimmed with the ECMAScript whitespace set (`.trim()`, `/\s/`). These
 * helpers reproduce that behaviour so limits, ordering and trimming stay byte-identical.
 * Invalid UTF-8 bytes decode as U+FFFD, one code unit per byte (see nextCodePoint).
 */
#include <cstddef>
#include <string>
#include <string_view>

namespace conflux {

/** Appends the UTF-8 encoding of a code point. */
void appendUtf8(std::string& out, char32_t codePoint);

/**
 * Decodes one UTF-8 code point at `i` (advancing it). Invalid bytes (bad lead, truncated or
 * bad continuation, overlong forms, surrogates, > U+10FFFF) yield U+FFFD and advance by one.
 */
char32_t nextCodePoint(std::string_view utf8, std::size_t& i);

/** `s.length` in JS: number of UTF-16 code units. */
std::size_t utf16Length(std::string_view utf8);

/** ECMAScript WhiteSpace + LineTerminator (the `\s` class and what `String#trim` removes). */
bool isJsWhitespace(char32_t codePoint);

/** `String#trim()`. */
std::string jsTrim(std::string_view utf8);

/** `text.replace(/\s+/g, ' ')`. */
std::string collapseJsWhitespace(std::string_view utf8);

/**
 * Longest prefix made of whole code points whose UTF-16 length is at most `maxUnits`.
 * Equals `s.slice(0, maxUnits)` except that a surrogate pair cut in half is dropped
 * (a lone surrogate cannot be held in UTF-8).
 */
std::string utf16Prefix(std::string_view utf8, std::size_t maxUnits);

/** Three-way comparison by UTF-16 code units, as JS `<` / default `Array#sort` compare. */
int utf16Compare(std::string_view a, std::string_view b);
inline bool utf16Less(std::string_view a, std::string_view b) { return utf16Compare(a, b) < 0; }

/** `String(n)` repeated: `'x'.repeat(n)`. Convenience for tests and padding. */
std::string repeatString(std::string_view s, std::size_t count);

}  // namespace conflux
