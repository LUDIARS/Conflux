#pragma once
#include <string>

#include "shared/result.hpp"

namespace conflux::evolution_streams {

/**
 * Slugs become single git ref path segments (evolution/<tide>/<variant>),
 * so they must not contain '/', spaces, '..' or ref-illegal characters.
 * Pattern: /^[a-z0-9][a-z0-9-]{0,39}$/
 */
Result<std::string> validateSlug(const std::string& kind, const std::string& slug);

}  // namespace conflux::evolution_streams
