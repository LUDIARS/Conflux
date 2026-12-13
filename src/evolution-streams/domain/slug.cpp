#include "evolution-streams/domain/slug.hpp"

namespace conflux::evolution_streams {

namespace {

bool lowerOrDigit(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }

/** /^[a-z0-9][a-z0-9-]{0,39}$/ */
bool matchesSlugPattern(const std::string& s) {
  if (s.empty() || s.size() > 40 || !lowerOrDigit(s[0])) return false;
  for (std::size_t i = 1; i < s.size(); ++i) {
    if (!lowerOrDigit(s[i]) && s[i] != '-') return false;
  }
  return true;
}

}  // namespace

Result<std::string> validateSlug(const std::string& kind, const std::string& slug) {
  if (!matchesSlugPattern(slug)) {
    return fail("invalid_slug", kind + " の識別名は英小文字・数字・ハイフン (先頭は英数字、40 文字以内) で指定してください");
  }
  if (slug == "main") {
    // 'main' is reserved for the mainline segment of the suffix naming style.
    return fail("reserved_slug", kind + " の識別名に main は使えません");
  }
  return slug;
}

}  // namespace conflux::evolution_streams
