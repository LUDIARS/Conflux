#pragma once
#include <filesystem>
#include <memory>

#include "adapters/storage/memory-database.hpp"

namespace conflux::adapters {

inline constexpr const char* STATE_FILE = "conflux-state.json";

/**
 * Whole-document JSON persistence (`{ "version": 1, "collections": {...} }`, the same document
 * the TypeScript implementation wrote). Writes replace the file atomically (temp file + rename)
 * so a crash never leaves a half-written state. A failed write throws to the caller.
 */
class JsonFileDatabase final : public MemoryDatabase {
 public:
  static std::shared_ptr<JsonFileDatabase> open(const std::filesystem::path& dataDir);

 protected:
  void persist(const Snapshot& snapshot) override;

 private:
  JsonFileDatabase(std::filesystem::path path, Snapshot snapshot);
  std::filesystem::path path_;
};

/** Parses a state document; throws std::runtime_error on an unsupported version or shape. */
Snapshot parseStateDocument(const std::string& text, const std::string& path);

}  // namespace conflux::adapters
