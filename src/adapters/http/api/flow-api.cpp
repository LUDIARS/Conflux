#include "adapters/http/api/flow-api.hpp"

#include <vector>

#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "evolution-streams/application/flow-use-cases.hpp"
#include "playable-results/application/flow-trigger.hpp"

namespace conflux::adapters::http {

namespace {

using evolution_streams::RuleChange;
using evolution_streams::RuleEntry;

/** `r && typeof r.key === 'string' && typeof r.text === 'string'` for one element. */
bool hasString(const Json& r, const char* key) {
  if (!r.is_object()) return false;
  auto it = r.find(key);
  return it != r.end() && it->is_string();
}

std::vector<RuleEntry> rules(const Json& body) {
  auto it = body.find("rules");
  if (it == body.end()) return {};
  const Json& value = *it;
  bool valid = value.is_array();
  if (valid) {
    for (const auto& r : value) valid = valid && hasString(r, "key") && hasString(r, "text");
  }
  if (!valid) throw BadRequestError("rules must be [{key,text}]");
  std::vector<RuleEntry> out;
  for (const auto& r : value) out.push_back(RuleEntry{r.at("key").get<std::string>(), r.at("text").get<std::string>()});
  return out;
}

/** `x === undefined || typeof x === 'string'`; fills `out` when it is a string. */
bool optionalString(const Json& c, const char* key, std::optional<std::string>& out) {
  auto it = c.find(key);
  if (it == c.end()) return true;
  if (!it->is_string()) return false;
  out = it->get<std::string>();
  return true;
}

std::vector<RuleChange> changes(const Json& body) {
  auto it = body.find("ruleChanges");
  if (it == body.end()) return {};
  const Json& value = *it;
  std::vector<RuleChange> out;
  bool valid = value.is_array();
  if (valid) {
    for (const auto& c : value) {
      RuleChange change;
      if (!hasString(c, "key") || !optionalString(c, "before", change.before) || !optionalString(c, "after", change.after)) {
        valid = false;
        break;
      }
      change.key = c.at("key").get<std::string>();
      out.push_back(std::move(change));
    }
  }
  if (!valid) throw BadRequestError("ruleChanges must be [{key,before?,after?}]");
  return out;
}

}  // namespace

void registerFlowApi(Router& router, const AppDeps& deps) {
  router.add("POST", "/api/projects/:code/tides", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    evolution_streams::TideDraft draft;
    draft.projectCode = p.at("code");
    draft.slug = str(b, "slug");
    draft.title = str(b, "title");
    draft.concept_ = str(b, "concept");
    return resultResponse(evolution_streams::createTide(deps, draft), 201);
  });

  router.add("POST", "/api/projects/:code/variants", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    const auto parent = optStr(b, "branchedFromVariantId");
    const auto commit = optStr(b, "branchedFromCommit");
    evolution_streams::VariantDraft draft;
    draft.projectCode = p.at("code");
    draft.tideId = str(b, "tideId");
    draft.slug = str(b, "slug");
    draft.title = str(b, "title");
    draft.concept_ = str(b, "concept");
    draft.rules = rules(b);
    if (parent) draft.branchedFrom = evolution_streams::BranchPoint{*parent, commit};
    return resultResponse(evolution_streams::createVariant(deps, draft), 201);
  });

  router.add("POST", "/api/projects/:code/variants/:variantId/revisions", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    const auto commit = optStr(b, "commit");
    evolution_streams::RevisionDraft draft;
    draft.projectCode = p.at("code");
    draft.variantId = p.at("variantId");
    draft.intent = str(b, "intent");
    draft.summary = optStr(b, "summary").value_or("");
    draft.ruleChanges = changes(b);
    draft.gitRef.branch = str(b, "branch");
    draft.gitRef.commit = commit;
    const auto revision = evolution_streams::recordRevision(deps, draft);
    if (!revision.ok()) return resultResponse(revision);
    const auto trigger = playable_results::onRevisionRecorded(deps, revision.value());
    const playable_results::TriggerDecision build =
        trigger.ok() ? trigger.value() : playable_results::TriggerDecision{playable_results::TriggerSkipped{trigger.error().message}};
    return jsonResponse(201, Json{{"revision", revision.value()}, {"build", build}});
  });
}

}  // namespace conflux::adapters::http
