#pragma once
/** Port of tests/support/seed.ts. */
#include <optional>
#include <stdexcept>
#include <string>

#include <doctest/doctest.h>

#include "evolution-streams/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"
#include "shared/result.hpp"
#include "support/fixtures.hpp"

namespace conflux::testing {

/** Throws (failing the test case) unless the result is ok. */
template <class T>
T unwrap(const Result<T>& result) {
  if (!result.ok()) throw std::runtime_error("expected ok, got " + result.error().code + ": " + result.error().message);
  return result.value();
}

/** `r.ok ? null : r.error.code`. */
template <class T>
std::optional<std::string> errorCode(const Result<T>& r) {
  if (r.ok()) return std::nullopt;
  return r.error().code;
}

struct Seeded {
  project_workspaces::ProjectWorkspace workspace;
  evolution_streams::Tide tide;
  evolution_streams::Variant variant;
};

struct SeedOptions {
  bool flowEnabled = false;
  /** Replaces the whole settings input (TS spread a partial over workspaceInput()). */
  std::optional<project_workspaces::WorkspaceSettingsInput> settings;
};

/** One project with one tide and one variant, optionally with Cf Flow observed as enabled. */
Seeded seedProject(const AppDeps& deps, const SeedOptions& options = {});

/** Records a succeeded build with one downloadable and one deployable artifact via the hook path. */
playable_results::Build seedPlayableBuild(const AppDeps& deps, const Seeded& seeded, const std::string& commit, double seq = 1);

}  // namespace conflux::testing
