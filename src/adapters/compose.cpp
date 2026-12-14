#include "adapters/compose.hpp"

namespace conflux::adapters {

http::AppDeps composeDeps(const std::shared_ptr<Database>& db, const Gateways& gateways, const Runtime& runtime) {
  http::AppDeps deps;
  deps.workspaces = collection<project_workspaces::ProjectWorkspace>(db, "workspaces");
  deps.tides = collection<evolution_streams::Tide>(db, "tides");
  deps.variants = collection<evolution_streams::Variant>(db, "variants");
  deps.revisions = collection<evolution_streams::Revision>(db, "revisions");
  deps.comments = collection<play_feedback::Comment>(db, "comments");
  deps.ratings = collection<play_feedback::Rating>(db, "ratings");
  deps.decisions = collection<adoption_decisions::AdoptionDecision>(db, "decisions");
  deps.requests = collection<implementation_requests::ImplementationRequest>(db, "requests");
  deps.selections = collection<flow_isolation::SelectionRecord>(db, "selections");
  deps.builds = collection<playable_results::Build>(db, "builds");
  deps.artifacts = collection<playable_results::Artifact>(db, "artifacts");
  deps.playtestResults = collection<playable_results::PlaytestResult>(db, "playtestResults");
  deps.deployments = collection<playable_results::Deployment>(db, "deployments");
  deps.signals = collection<cc_management_feed::OutboxEntry>(db, "signals");
  deps.registry = gateways.registry;
  deps.harness = gateways.harness;
  deps.spawner = gateways.spawner;
  deps.buildTrigger = gateways.buildTrigger;
  deps.identity = gateways.identity;
  deps.deployTarget = gateways.deployTarget;
  deps.managementEvents = gateways.managementEvents;
  deps.clock = runtime.clock;
  deps.ids = runtime.ids;
  deps.hookToken = runtime.hookToken;
  deps.mode = runtime.mode;
  deps.workspacesSerial = std::make_shared<KeyedSerializer>();
  deps.buildsSerial = std::make_shared<KeyedSerializer>();
  deps.playtestResultsSerial = std::make_shared<KeyedSerializer>();
  deps.signalsSerial = std::make_shared<KeyedSerializer>();
  return deps;
}

}  // namespace conflux::adapters
