#pragma once
/** SHA-256 (FIPS 180-4), for `createHash('sha256').update(text).digest('hex')`. */
#include <string>
#include <string_view>

namespace conflux {

/** Lower-case hex digest of the UTF-8 bytes of `data`. */
std::string sha256Hex(std::string_view data);

}  // namespace conflux
