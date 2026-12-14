#include "playable-results/domain/build-events.hpp"

#include "shared/js-number.hpp"
#include "shared/text.hpp"

namespace conflux::playable_results {

namespace {

bool isTerminal(BuildState state) { return state == BuildState::Succeeded || state == BuildState::Failed; }

/** /^https?:\/\// */
bool isHttpUri(const std::string& uri) { return uri.rfind("http://", 0) == 0 || uri.rfind("https://", 0) == 0; }

Result<Unit> validateArtifacts(const std::vector<ReportedArtifact>& artifacts) {
  for (const auto& a : artifacts) {
    if (jsTrim(a.platform).empty()) return fail("invalid_artifact", "成果物の平台が空です");
    if (a.delivery != ArtifactDelivery::Download && a.delivery != ArtifactDelivery::Deployable) {
      return fail("invalid_artifact", "成果物の配布種別が不明です");
    }
    if (!isHttpUri(a.uri)) return fail("invalid_artifact", "成果物の URI は http(s) で指定してください");
  }
  return Unit{};
}

}  // namespace

Result<BuildEventEffect> applyBuildEvent(const Build& build, const BuildEvent& event, const std::function<std::string()>& newArtifactId,
                                         const std::string& at) {
  if (event.projectCode != build.projectCode || event.variantId != build.variantId || event.commit != build.commit) {
    return fail("build_event_mismatch", "ビルドイベントの対象がビルド記録と一致しません");
  }
  if (!jsIsInteger(event.seq) || event.seq < 1) return fail("invalid_build_event", "イベント番号は 1 以上の整数です");
  if (event.seq <= build.eventSeq) return BuildEventEffect{BuildEventIgnored{"duplicate_or_stale", build}};
  if (isTerminal(build.state)) return BuildEventEffect{BuildEventIgnored{"already_terminal", build}};

  const std::vector<ReportedArtifact> reported = event.artifacts.value_or(std::vector<ReportedArtifact>{});
  if (auto checked = validateArtifacts(reported); !checked) return checked.failure();
  if (event.state != BuildState::Succeeded && !reported.empty()) {
    return fail("invalid_build_event", "成功以外のイベントに成果物は付けられません");
  }

  BuildEventApplied applied;
  for (const auto& a : reported) {
    Artifact artifact;
    artifact.id = newArtifactId();
    artifact.projectCode = build.projectCode;
    artifact.buildId = build.id;
    artifact.tideId = build.tideId;
    artifact.variantId = build.variantId;
    artifact.commit = build.commit;
    artifact.platform = a.platform;
    artifact.delivery = a.delivery;
    artifact.uri = a.uri;
    if (a.sha256 && !a.sha256->empty()) artifact.sha256 = a.sha256;
    artifact.sizeBytes = a.sizeBytes;
    artifact.createdAt = at;
    applied.artifacts.push_back(std::move(artifact));
  }
  applied.build = build;
  applied.build.state = event.state;
  applied.build.eventSeq = event.seq;
  if (event.logUri && !event.logUri->empty()) applied.build.logUri = event.logUri;
  if (event.failureSummary && !event.failureSummary->empty()) applied.build.failureSummary = event.failureSummary;
  applied.build.updatedAt = at;
  return BuildEventEffect{std::move(applied)};
}

void to_json(Json& j, const BuildEventEffect& v) {
  j = Json::object();
  if (const auto* ignored = std::get_if<BuildEventIgnored>(&v)) {
    j["kind"] = "ignored";
    j["reason"] = ignored->reason;
    j["build"] = ignored->build;
  } else {
    const auto& applied = std::get<BuildEventApplied>(v);
    j["kind"] = "applied";
    j["build"] = applied.build;
    j["artifacts"] = applied.artifacts;
  }
}

}  // namespace conflux::playable_results
