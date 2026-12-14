#include <doctest/doctest.h>

#include "evolution-streams/application/proposal-intake.hpp"
#include "evolution-streams/domain/model.hpp"
#include "evolution-streams/domain/proposal-rules.hpp"
#include "evolution-streams/domain/tide-closure.hpp"
#include "shared/text.hpp"

using namespace conflux;
using namespace conflux::evolution_streams;


namespace {

const std::string at = "2026-12-13T00:00:00.000Z";

template <class T>
T unwrap(const Result<T>& r) {
  REQUIRE_MESSAGE(r.ok(), (r.ok() ? std::string() : r.error().code + ": " + r.error().message));
  return r.value();
}

Tide legacyTide() {
  Tide t;
  t.id = "tide-1";
  t.projectCode = "KD";
  t.slug = "rush";
  t.title = "速攻";
  t.concept_ = "短期決着";
  t.createdAt = at;
  return t;
}

const TideClosureDraft draft{"試遊で面白さが伸びない", ProposalOrigin::Ai, "calliope"};

}  // namespace

TEST_SUITE("tide closure (C-25)") {
  TEST_CASE("reads legacy rows without a status as open") {
    CHECK(tideStatus(legacyTide()) == TideStatus::Open);
    CHECK(withTideStatus(legacyTide()).status == TideStatus::Open);
  }

  TEST_CASE("records reason, origin, actor and time, then keeps the first closure on repeats") {
    const auto first = unwrap(planTideClosure(legacyTide(), draft, at));
    REQUIRE(std::holds_alternative<TideClosed>(first));
    const Tide& closed = closedTideOf(first);
    CHECK(closed.status == TideStatus::Closed);
    CHECK(closed.closure == TideClosure{draft.reason, ProposalOrigin::Ai, "calliope", at});

    const auto again =
        unwrap(planTideClosure(closed, TideClosureDraft{"別の理由", ProposalOrigin::Human, "director"}, "2026-12-14T00:00:00.000Z"));
    CHECK(std::holds_alternative<TideAlreadyClosed>(again));
    CHECK(closedTideOf(again).closure == closed.closure);
  }

  TEST_CASE("rejects empty or oversized reasons and actors") {
    auto with = [](std::string reason, std::string closedBy) { return TideClosureDraft{std::move(reason), draft.origin, std::move(closedBy)}; };
    for (const auto& bad : {with("  ", draft.closedBy), with(std::string(2001, 'x'), draft.closedBy), with(draft.reason, ""),
                            with(draft.reason, std::string(257, 'x'))}) {
      const auto result = planTideClosure(legacyTide(), bad, at);
      REQUIRE_FALSE(result.ok());
      CHECK(result.error().code == "invalid_closure");
    }
    CHECK(planTideClosure(legacyTide(), with(std::string(2000, 'x'), std::string(256, 'y')), at).ok());
    // Limits count UTF-16 code units, like the TypeScript `.length`.
    CHECK(planTideClosure(legacyTide(), with(repeatString("あ", 2000), "y"), at).ok());
    CHECK_FALSE(planTideClosure(legacyTide(), with(repeatString("🎮", 1001), "y"), at).ok());
  }
}

TEST_SUITE("proposals against closed tides") {
  const Tide closed = closedTideOf(planTideClosure(legacyTide(), draft, at).value());

  Variant proposedVariant() {
    Variant v;
    v.id = "variant-1";
    v.projectCode = "KD";
    v.tideId = closed.id;
    v.slug = "p-1";
    v.title = "提案";
    v.concept_ = "要約";
    v.proposal = VariantProposal{"di-1", ProposalOrigin::Ai, {}};
    v.createdAt = at;
    return v;
  }

  Result<ProposalPlan> base(const ProposalDraft& proposal, const std::vector<Variant>& variants = {}) {
    return planProposal(ProposalInput{proposal, {closed}, variants, 0, 3, "p-2", Stamp{"tide-2", at}, Stamp{"variant-2", at}});
  }

  const ProposalDraft proposal{"di-2", "KD", "新案", "要約", std::string("rush"), ProposalOrigin::Ai, {}};

  TEST_CASE("refuses a new proposal with tide_closed") {
    const auto result = base(proposal);
    REQUIRE_FALSE(result.ok());
    CHECK(result.error().code == "tide_closed");
  }

  TEST_CASE("still answers a replay of an earlier proposal with its variant") {
    ProposalDraft replay = proposal;
    replay.proposalId = "di-1";
    const auto result = unwrap(base(replay, {proposedVariant()}));
    REQUIRE(std::holds_alternative<ExistingProposal>(result));
    CHECK(std::get<ExistingProposal>(result).variant.id == proposedVariant().id);
  }

  TEST_CASE("does not count variants of a closed tide as active") {
    Variant open = proposedVariant();
    open.id = "variant-3";
    open.tideId = "tide-open";
    Tide openTide = legacyTide();
    openTide.id = "tide-open";
    openTide.slug = "open";
    CHECK(countActiveVariants({proposedVariant(), open}, {}, {closed, openTide}) == 1);
    CHECK(countActiveVariants({proposedVariant(), open}, {}, {legacyTide(), openTide}) == 2);
  }
}
