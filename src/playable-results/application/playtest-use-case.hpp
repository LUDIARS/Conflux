#pragma once
#include <memory>

#include "cc-management-feed/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "playable-results/domain/playtest-result.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"
#include "shared/serial-by-key.hpp"

namespace conflux::playable_results {

/**
 * `PlaytestDeps & SignalQueueDeps` (`{ builds, playtestResults }` plus the outbox).
 * `playtestResultsSerial` is the `serialByKey(deps.playtestResults, …)` scope.
 */
struct PlaytestDeps {
  std::shared_ptr<RecordStore<Build>> builds;
  std::shared_ptr<RecordStore<PlaytestResult>> playtestResults;
  std::shared_ptr<RecordStore<cc_management_feed::OutboxEntry>> signals;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<KeyedSerializer> playtestResultsSerial;
  std::shared_ptr<KeyedSerializer> signalsSerial;

  PlaytestDeps() = default;
  template <class D>
  PlaytestDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : builds(d.builds),
        playtestResults(d.playtestResults),
        signals(d.signals),
        clock(d.clock),
        playtestResultsSerial(d.playtestResultsSerial),
        signalsSerial(d.signalsSerial) {}
};

Result<PlaytestResult> recordPlaytestResult(const PlaytestDeps& deps, const PlaytestResult& input);

}  // namespace conflux::playable_results
