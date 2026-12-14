#pragma once
/** `JSON.stringify(value)` with JavaScript number formatting (`0.2`, `1e-7`, `1e+21`, NaN as null). */
#include <string>

#include "shared/json.hpp"

namespace conflux {

std::string jsJsonStringify(const Json& value);

}  // namespace conflux
