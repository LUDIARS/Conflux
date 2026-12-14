#pragma once
/**
 * Serialises a read/modify/write sequence for one record within a store
 * (port of serialByKey). Distinct keys proceed in parallel.
 */
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <utility>

namespace conflux {

class KeyedSerializer {
 public:
  template <class F>
  auto run(const std::string& key, F&& operation) -> decltype(operation()) {
    Guard guard(*this, key);
    return std::forward<F>(operation)();
  }

 private:
  struct Guard {
    Guard(KeyedSerializer& s, std::string k) : self(s), key(std::move(k)) {
      std::unique_lock lock(self.mu_);
      self.cv_.wait(lock, [&] { return self.busy_.find(key) == self.busy_.end(); });
      self.busy_.emplace(key, true);
    }
    ~Guard() {
      {
        std::lock_guard lock(self.mu_);
        self.busy_.erase(key);
      }
      self.cv_.notify_all();
    }
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;
    KeyedSerializer& self;
    std::string key;
  };

  std::mutex mu_;
  std::condition_variable cv_;
  std::map<std::string, bool> busy_;
};

}  // namespace conflux
