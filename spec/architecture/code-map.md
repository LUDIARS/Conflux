# コード対応表

各ファイルが実装・検証する仕様とドメイン。所属の正本は `spec/domains/*.domain.json`、仕様本文は `spec/feature/*.md`。

C++20 実装 (TypeScript 版は `33434b2` を最後に削除)。`x.{hpp,cpp}` は宣言 (`.hpp`) と実装 (`.cpp`) の組、
`.hpp` だけのものは型・port・ヘッダのみの部品。テストは `tests/**/*.test.cpp` (doctest、`tests/test-main.cpp` が main)。
Augur 契約の述語は `contracts/*.contract.hpp` (共通部品 `contracts/contract-support.hpp`、実行時は
`include/augur/contract_runtime.hpp`)。受入の対応は [cc.acceptance.json](../../cc.acceptance.json)。
Web UI (旧 `src/adapters/http/html/**`、`page-routes`) は C++ 版に無い (CF-WEB-001 廃止)。

## evolution-streams (CF-FLOW-001 / CF-GRAPH-001 / CF-TIDE-CLOSE-001)

- `src/evolution-streams/application/flow-use-cases.{hpp,cpp}`
- `src/evolution-streams/application/project-overview.{hpp,cpp}`
- `src/evolution-streams/application/proposal-intake.{hpp,cpp}`
- `src/evolution-streams/application/tide-closure.{hpp,cpp}`
- `src/evolution-streams/domain/branch-naming.{hpp,cpp}`
- `src/evolution-streams/domain/flow-graph.{hpp,cpp}`
- `src/evolution-streams/domain/flow-rules.{hpp,cpp}`
- `src/evolution-streams/domain/graph-layout.{hpp,cpp}`
- `src/evolution-streams/domain/model.{hpp,cpp}`
- `src/evolution-streams/domain/proposal-rules.{hpp,cpp}`
- `src/evolution-streams/domain/slug.{hpp,cpp}`
- `src/evolution-streams/domain/tide-closure.{hpp,cpp}`
- `src/evolution-streams/domain/variant-comparison.{hpp,cpp}`
- `tests/evolution-streams/branch-naming.test.cpp`
- `tests/evolution-streams/flow-graph.test.cpp`
- `tests/evolution-streams/flow-rules.test.cpp`
- `tests/evolution-streams/flow-use-cases.test.cpp`
- `tests/evolution-streams/tide-closure.test.cpp`

## play-feedback (CF-COMMENT-001 / CF-DEBUG-001)

- `src/play-feedback/application/feedback-use-cases.{hpp,cpp}`
- `src/play-feedback/domain/comment-rules.{hpp,cpp}`
- `src/play-feedback/domain/debug-intake.{hpp,cpp}`
- `src/play-feedback/domain/model.{hpp,cpp}`
- `src/play-feedback/domain/rating-rules.{hpp,cpp}`
- `src/play-feedback/domain/trace.{hpp,cpp}`
- `tests/play-feedback/feedback-rules.test.cpp`
- `tests/play-feedback/feedback-use-cases.test.cpp`

## cc-management-feed (CF-MGMT-01)

- `src/adapters/cc/cc-management-events-gateway.{hpp,cpp}`
- `src/cc-management-feed/application/signal-delivery-loop.{hpp,cpp}`
- `src/cc-management-feed/application/signal-use-cases.{hpp,cpp}`
- `src/cc-management-feed/domain/model.{hpp,cpp}`
- `src/cc-management-feed/domain/outcome-signals.{hpp,cpp}`
- `src/cc-management-feed/domain/signal-rules.{hpp,cpp}`
- `src/cc-management-feed/ports.hpp`
- `tests/cc-management-feed/outcome-intake.test.cpp`
- `tests/cc-management-feed/outcome-signals.test.cpp`
- `tests/cc-management-feed/signal-delivery-loop.test.cpp`
- `tests/cc-management-feed/signal-rules.test.cpp`
- `tests/cc-management-feed/signal-use-cases.test.cpp`

## adoption-decisions (CF-MERGE-001 / CF-TOP-RATED-001)

- `src/adoption-decisions/application/auto-evaluate.{hpp,cpp}`
- `src/adoption-decisions/application/autonomous-adoption-status.{hpp,cpp}`
- `src/adoption-decisions/application/decision-use-cases.{hpp,cpp}`
- `src/adoption-decisions/application/top-rated-variants.{hpp,cpp}`
- `src/adoption-decisions/domain/adoption-evidence.{hpp,cpp}`
- `src/adoption-decisions/domain/auto-adoption-rules.{hpp,cpp}`
- `src/adoption-decisions/domain/auto-decision.{hpp,cpp}`
- `src/adoption-decisions/domain/decision-history.{hpp,cpp}`
- `src/adoption-decisions/domain/decision-rules.{hpp,cpp}`
- `src/adoption-decisions/domain/model.{hpp,cpp}`
- `src/adoption-decisions/domain/top-rated.{hpp,cpp}`
- `tests/adoption-decisions/auto-adoption-rules.test.cpp`
- `tests/adoption-decisions/decision-use-cases.test.cpp`
- `tests/adoption-decisions/decision.test.cpp`
- `tests/adoption-decisions/top-rated.test.cpp`

## project-workspaces (CF-PROJECT-001)

- `src/project-workspaces/application/autonomous-adoption-settings.{hpp,cpp}`
- `src/project-workspaces/application/workspace-use-cases.{hpp,cpp}`
- `src/project-workspaces/domain/autonomous-adoption-policy.{hpp,cpp}`
- `src/project-workspaces/domain/flow-observation.{hpp,cpp}`
- `src/project-workspaces/domain/model.{hpp,cpp}`
- `src/project-workspaces/domain/workspace-rules.{hpp,cpp}`
- `src/project-workspaces/ports.hpp`
- `tests/project-workspaces/workspace-rules.test.cpp`
- `tests/project-workspaces/workspace-use-cases.test.cpp`

## implementation-requests (CF-SPAWN-001)

- `src/implementation-requests/application/request-use-cases.{hpp,cpp}`
- `src/implementation-requests/domain/model.{hpp,cpp}`
- `src/implementation-requests/domain/request-rules.{hpp,cpp}`
- `src/implementation-requests/ports.hpp`
- `tests/implementation-requests/request-use-cases.test.cpp`

## playable-results (CF-ARTIFACT-001 / CF-BUILD-001 / CF-DEPLOY-001)

- `src/playable-results/application/build-use-cases.{hpp,cpp}`
- `src/playable-results/application/deploy-use-cases.{hpp,cpp}`
- `src/playable-results/application/flow-trigger.{hpp,cpp}`
- `src/playable-results/application/playtest-use-case.{hpp,cpp}`
- `src/playable-results/domain/build-events.{hpp,cpp}`
- `src/playable-results/domain/build-requests.{hpp,cpp}`
- `src/playable-results/domain/deploy-authorization.{hpp,cpp}`
- `src/playable-results/domain/model.{hpp,cpp}`
- `src/playable-results/domain/playtest-result.{hpp,cpp}`
- `src/playable-results/domain/result-status.{hpp,cpp}`
- `src/playable-results/ports.hpp`
- `tests/playable-results/deploy-authorization.test.cpp`
- `tests/playable-results/result-rules.test.cpp`
- `tests/playable-results/result-use-cases.test.cpp`

## flow-isolation (CF-HARNESS-001)

- `src/flow-isolation/application/selection-use-cases.{hpp,cpp}`
- `src/flow-isolation/domain/selection-record.{hpp,cpp}`
- `src/flow-isolation/domain/selection.{hpp,cpp}`
- `src/flow-isolation/ports.hpp`
- `tests/flow-isolation/selection.test.cpp`

## platform-foundation (CF-DESIGN-001 (基盤・配信面・Cc adapter) / CF-OPS-001 (運用))

- `contracts/admit-debug-post.contract.hpp`
- `contracts/admit-web-request.contract.hpp`
- `contracts/adoption-signal.contract.hpp`
- `contracts/apply-integration-report.contract.hpp`
- `contracts/apply-rule-changes.contract.hpp`
- `contracts/assess-adoption.contract.hpp`
- `contracts/assess-checkout.contract.hpp`
- `contracts/authorize-deploy.contract.hpp`
- `contracts/build-signal.contract.hpp`
- `contracts/contract-support.hpp`
- `contracts/describe-health.contract.hpp`
- `contracts/next-spawn-action.contract.hpp`
- `contracts/plan-auto-decision.contract.hpp`
- `contracts/plan-comment.contract.hpp`
- `contracts/plan-decision.contract.hpp`
- `contracts/plan-flow-build.contract.hpp`
- `contracts/plan-proposal.contract.hpp`
- `contracts/plan-tide-closure.contract.hpp`
- `contracts/plan-variant.contract.hpp`
- `contracts/plan-workspace.contract.hpp`
- `contracts/playtest-signal.contract.hpp`
- `contracts/project-flow-graph.contract.hpp`
- `contracts/rank-top-rated.contract.hpp`
- `contracts/resolve-cc-base-url.contract.hpp`
- `contracts/summarize-ratings.contract.hpp`
- `contracts/tide-closed-signal.contract.hpp`
- `contracts/variant-result-status.contract.hpp`
- `include/augur/contract_runtime.hpp`
- `src/adapters/cc/cc-build-trigger-gateway.{hpp,cpp}`
- `src/adapters/cc/cc-harness-gateway.{hpp,cpp}`
- `src/adapters/cc/cc-http-client.{hpp,cpp}`
- `src/adapters/cc/cc-identity-gateway.{hpp,cpp}`
- `src/adapters/cc/cc-project-registry.{hpp,cpp}`
- `src/adapters/cc/cc-spawn-gateway.{hpp,cpp}`
- `src/adapters/cc/portus-cc-transport.{hpp,cpp}`
- `src/adapters/cc/status-mapping.hpp`
- `src/adapters/compose.{hpp,cpp}`
- `src/adapters/config/cc-url.{hpp,cpp}`
- `src/adapters/config/load-config.{hpp,cpp}`
- `src/adapters/config/web-access.{hpp,cpp}`
- `src/adapters/deploy/unconfigured-deploy-gateway.{hpp,cpp}`
- `src/adapters/http/api/autonomous-adoption-api.{hpp,cpp}`
- `src/adapters/http/api/decision-api.{hpp,cpp}`
- `src/adapters/http/api/feedback-api.{hpp,cpp}`
- `src/adapters/http/api/flow-api.{hpp,cpp}`
- `src/adapters/http/api/hook-api.{hpp,cpp}`
- `src/adapters/http/api/results-api.{hpp,cpp}`
- `src/adapters/http/api/tide-api.{hpp,cpp}`
- `src/adapters/http/api/work-api.{hpp,cpp}`
- `src/adapters/http/api/workspace-api.{hpp,cpp}`
- `src/adapters/http/app-deps.hpp`
- `src/adapters/http/create-app.{hpp,cpp}`
- `src/adapters/http/health.{hpp,cpp}`
- `src/adapters/http/hook-auth.{hpp,cpp}`
- `src/adapters/http/host-matching.{hpp,cpp}`
- `src/adapters/http/host-origin-guard.{hpp,cpp}`
- `src/adapters/http/http-server.{hpp,cpp}`
- `src/adapters/http/http-types.{hpp,cpp}`
- `src/adapters/http/request-parsing.{hpp,cpp}`
- `src/adapters/http/responses.{hpp,cpp}`
- `src/adapters/http/router.{hpp,cpp}`
- `src/adapters/http/url-host.{hpp,cpp}`
- `src/adapters/http/url-search-params.{hpp,cpp}`
- `src/adapters/js-semantics.{hpp,cpp}`
- `src/adapters/storage/json-file-database.{hpp,cpp}`
- `src/adapters/storage/memory-database.{hpp,cpp}`
- `src/main.cpp`
- `src/shared/external-outcome.hpp`
- `src/shared/js-json.{hpp,cpp}`
- `src/shared/js-key-order.hpp`
- `src/shared/js-number.{hpp,cpp}`
- `src/shared/js-record.hpp`
- `src/shared/json.hpp`
- `src/shared/record-store.hpp`
- `src/shared/result.hpp`
- `src/shared/runtime.{hpp,cpp}`
- `src/shared/serial-by-key.hpp`
- `src/shared/sha256.{hpp,cpp}`
- `src/shared/text.{hpp,cpp}`
- `tests/adapters/autonomous-adoption-api.test.cpp`
- `tests/adapters/cc-gateways.test.cpp`
- `tests/adapters/cc-http-client.test.cpp`
- `tests/adapters/hook-auth.test.cpp`
- `tests/adapters/http-app.test.cpp`
- `tests/adapters/http-platform.test.cpp`
- `tests/adapters/http-server.test.cpp`
- `tests/adapters/portus-cc-transport.test.cpp`
- `tests/adapters/raw-http.hpp`
- `tests/adapters/service-operation.test.cpp`
- `tests/adapters/storage-and-config.test.cpp`
- `tests/adapters/tide-api.test.cpp`
- `tests/shared/contracts-domain.test.cpp`
- `tests/shared/contracts.test.cpp`
- `tests/shared/hash-and-stringify.test.cpp`
- `tests/shared/kernel.test.cpp`
- `tests/shared/model-json.test.cpp`
- `tests/support/fixtures.{hpp,cpp}`
- `tests/support/seed.{hpp,cpp}`
- `tests/test-main.cpp`
