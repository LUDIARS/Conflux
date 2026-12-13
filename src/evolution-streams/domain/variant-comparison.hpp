#pragma once
#include <optional>
#include <string>
#include <vector>

#include "evolution-streams/domain/model.hpp"
#include "shared/json.hpp"

namespace conflux::evolution_streams {

enum class RuleDiffState { Same, Differs, OnlyLeft, OnlyRight };

}  // namespace conflux::evolution_streams

CONFLUX_ENUM_STRINGS(conflux::evolution_streams::RuleDiffState,
                     {conflux::evolution_streams::RuleDiffState::Same, "same"},
                     {conflux::evolution_streams::RuleDiffState::Differs, "differs"},
                     {conflux::evolution_streams::RuleDiffState::OnlyLeft, "only-left"},
                     {conflux::evolution_streams::RuleDiffState::OnlyRight, "only-right"})

namespace conflux::evolution_streams {

struct RuleDiffRow {
  std::string key;
  std::optional<std::string> left;
  std::optional<std::string> right;
  RuleDiffState state = RuleDiffState::Same;
};

struct VariantSide {
  std::string id;
  std::string title;
  std::string concept_;
};

struct VariantComparison {
  VariantSide left;
  VariantSide right;
  std::vector<RuleDiffRow> rules;
};

/** Side-by-side concept_ and rule comparison of two variants (CF-GRAPH-001). */
VariantComparison compareVariants(const Variant& left, const Variant& right);

void to_json(Json& j, const RuleDiffRow& v);
void to_json(Json& j, const VariantSide& v);
void to_json(Json& j, const VariantComparison& v);

}  // namespace conflux::evolution_streams
