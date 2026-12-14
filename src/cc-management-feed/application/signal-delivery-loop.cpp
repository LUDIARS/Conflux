#include "cc-management-feed/application/signal-delivery-loop.hpp"

#include <utility>

namespace conflux::cc_management_feed {

SignalDeliveryLoop::SignalDeliveryLoop(SignalDeps deps, std::function<void(std::exception_ptr)> onError, std::chrono::milliseconds interval)
    : deps_(std::move(deps)), onError_(std::move(onError)), interval_(interval) {
  // Node clamps setInterval delays below 1 ms to 1 ms.
  if (interval_ < std::chrono::milliseconds(1)) interval_ = std::chrono::milliseconds(1);
  thread_ = std::thread([this] { run(); });
}

SignalDeliveryLoop::~SignalDeliveryLoop() { stop(); }

void SignalDeliveryLoop::stop() {
  {
    std::lock_guard lock(mu_);
    stopped_ = true;
  }
  cv_.notify_all();
  if (thread_.joinable() && thread_.get_id() != std::this_thread::get_id()) thread_.join();
}

void SignalDeliveryLoop::run() {
  using Clock = std::chrono::steady_clock;
  auto nextTick = Clock::now() + interval_;
  for (;;) {
    {
      std::unique_lock lock(mu_);
      if (cv_.wait_until(lock, nextTick, [this] { return stopped_; })) return;
    }
    try {
      deliverDueSignals(deps_);
    } catch (...) {
      if (onError_) onError_(std::current_exception());
    }
    // Interval ticks that fell inside the pass are skipped, as the TS guard skipped them.
    const auto now = Clock::now();
    do {
      nextTick += interval_;
    } while (nextTick <= now);
  }
}

std::unique_ptr<SignalDeliveryLoop> startSignalDelivery(const SignalDeps& deps, std::function<void(std::exception_ptr)> onError,
                                                        std::chrono::milliseconds intervalMs) {
  return std::make_unique<SignalDeliveryLoop>(deps, std::move(onError), intervalMs);
}

}  // namespace conflux::cc_management_feed
