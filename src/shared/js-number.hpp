#pragma once
/**
 * JavaScript number semantics that business rules depend on: `String(n)` / template literal
 * formatting, `Number(text)` parsing, `Math.round`, `Number.isInteger` / `isSafeInteger`.
 */
#include <string>
#include <string_view>

namespace conflux {

/** `String(n)` (Number::toString with radix 10): shortest round-trip digits, JS layout. */
std::string jsNumberToString(double value);

/** `Number(text)`: trims JS whitespace, empty is 0, accepts 0x/0o/0b and Infinity, else NaN. */
double jsStringToNumber(std::string_view text);

/** `Math.round(x)`: rounds half toward +Infinity. */
double jsMathRound(double value);

/** `Number.isInteger(x)`. */
bool jsIsInteger(double value);

/** `Number.isSafeInteger(x)`. */
bool jsIsSafeInteger(double value);

}  // namespace conflux
