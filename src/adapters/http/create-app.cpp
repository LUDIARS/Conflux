#include "adapters/http/create-app.hpp"

#include "adapters/http/api/autonomous-adoption-api.hpp"
#include "adapters/http/api/decision-api.hpp"
#include "adapters/http/api/feedback-api.hpp"
#include "adapters/http/api/flow-api.hpp"
#include "adapters/http/api/hook-api.hpp"
#include "adapters/http/api/results-api.hpp"
#include "adapters/http/api/tide-api.hpp"
#include "adapters/http/api/work-api.hpp"
#include "adapters/http/api/workspace-api.hpp"

namespace conflux::adapters::http {

Router createApp(const AppDeps& deps) {
  Router router;
  // registerPageRoutes (Web UI) is intentionally not ported.
  registerWorkspaceApi(router, deps);
  registerFlowApi(router, deps);
  registerFeedbackApi(router, deps);
  registerWorkApi(router, deps);
  registerResultsApi(router, deps);
  registerDecisionApi(router, deps);
  registerHookApi(router, deps);
  registerAutonomousAdoptionApi(router, deps);
  registerTideApi(router, deps);
  return router;
}

}  // namespace conflux::adapters::http
