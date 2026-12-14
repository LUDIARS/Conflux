#pragma once
#include <chrono>
#include <condition_variable>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

#include "cc-management-feed/application/signal-use-cases.hpp"

namespace conflux::cc_management_feed {

/**
 * Runs one delivery pass at a time on a fixed interval; passes never overlap (a background
 * thread plays the role of the TS `setInterval`, ticks that fall inside a running pass are
 * skipped). A pass that throws is reported to `onError` and the loop keeps going.
 */
class SignalDeliveryLoop {
 public:
  SignalDeliveryLoop(SignalDeps deps, std::function<void(std::exception_ptr)> onError, std::chrono::milliseconds interval);
  /** Stops the loop (see stop()). */
  ~SignalDeliveryLoop();
  SignalDeliveryLoop(const SignalDeliveryLoop&) = delete;
  SignalDeliveryLoop& operator=(const SignalDeliveryLoop&) = delete;

  /** Stops scheduling and waits for the send in flight to store its result. Idempotent. */
  void stop();

 private:
  void run();

  SignalDeps deps_;
  std::function<void(std::exception_ptr)> onError_;
  std::chrono::milliseconds interval_;
  std::mutex mu_;
  std::condition_variable cv_;
  bool stopped_ = false;
  std::thread thread_;
};

std::unique_ptr<SignalDeliveryLoop> startSignalDelivery(const SignalDeps& deps, std::function<void(std::exception_ptr)> onError,
                                                        std::chrono::milliseconds intervalMs = std::chrono::milliseconds(10'000));

}  // namespace conflux::cc_management_feed
