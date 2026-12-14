// C++-only: the TS signal-delivery loop had no test. Checks the timer semantics the port keeps:
// passes run on the interval, a throwing pass is reported and the loop continues, stop() waits.
#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>

#include "cc-management-feed/application/signal-delivery-loop.hpp"
#include "cc-management-feed/application/signal-use-cases.hpp"
#include "play-feedback/application/feedback-use-cases.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::cc_management_feed;

namespace {

class ThrowingGateway final : public CcManagementEventsGateway {
 public:
  std::atomic<int> calls{0};
  ExternalOutcome<EventCreated> send(const ManagementSignal&) override {
    ++calls;
    throw std::runtime_error("boom");
  }
};

template <class Pred>
bool eventually(Pred pred) {
  for (int i = 0; i < 400; ++i) {
    if (pred()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return pred();
}

void queueOneComment(const AppDeps& deps) {
  const auto s = seedProject(deps);
  play_feedback::CommentDraft d;
  d.projectCode = "KD";
  d.variantId = s.variant.id;
  d.author = play_feedback::HumanAuthor{"p"};
  d.body = "x";
  queueFeedbackSignals(deps, {unwrap(play_feedback::postComment(deps, d)), std::nullopt});
}

}  // namespace

TEST_SUITE("signal delivery loop") {
  TEST_CASE("delivers queued entries on the interval and stops cleanly") {
    auto t = testDeps();
    auto& deps = t.deps;
    auto& gateways = t.gateways;
    queueOneComment(deps);
    std::atomic<int> errors{0};
    auto loop = startSignalDelivery(deps, [&](std::exception_ptr) { ++errors; }, std::chrono::milliseconds(10));
    CHECK(eventually([&] { return deps.signals->listAll()[0].status == OutboxStatus::Delivered; }));
    loop->stop();
    loop->stop();
    CHECK(errors == 0);
    const auto lock = gateways->lock();
    CHECK(gateways->calls.management.size() == 1);
  }

  TEST_CASE("reports a failing pass to onError and keeps running") {
    auto t = testDeps();
    auto& deps = t.deps;
    queueOneComment(deps);
    auto throwing = std::make_shared<ThrowingGateway>();
    auto withGateway = deps;
    withGateway.managementEvents = throwing;
    std::atomic<int> errors{0};
    auto loop = startSignalDelivery(withGateway, [&](std::exception_ptr) { ++errors; }, std::chrono::milliseconds(10));
    CHECK(eventually([&] { return errors >= 2; }));
    loop.reset();  // destructor stops and joins
    const int after = throwing->calls;
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    CHECK(throwing->calls == after);
  }
}
