#include "adapters/http/api/feedback-api.hpp"

#include <exception>
#include <iostream>
#include <optional>
#include <variant>

#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "cc-management-feed/application/signal-use-cases.hpp"
#include "play-feedback/application/feedback-use-cases.hpp"

namespace conflux::adapters::http {

namespace {

using play_feedback::Comment;
using play_feedback::CommentAuthor;
using play_feedback::Rating;

CommentAuthor author(const Json& b) {
  const std::string kind = optStr(b, "authorKind").value_or("human");
  if (kind == "human") return play_feedback::HumanAuthor{str(b, "author")};
  if (kind == "ai-summary") {
    play_feedback::AiSummaryAuthor a;
    a.agent = str(b, "agent");
    a.sourceCommentIds = strList(b, "sourceCommentIds");
    return a;
  }
  throw BadRequestError("authorKind must be human or ai-summary");
}

/** Queues what was stored for the Cc management feed; a failed queue never undoes the post. */
template <class T, class Stored>
const Result<T>& withSignals(const AppDeps& deps, const Result<T>& result, Stored stored) {
  if (result.ok()) {
    try {
      cc_management_feed::queueFeedbackSignals(deps, stored(result.value()));
    } catch (const std::exception& error) {
      std::cerr << "[conflux] management signal queue failed: " << error.what() << "\n" << std::flush;
    } catch (...) {
      std::cerr << "[conflux] management signal queue failed: unknown exception\n" << std::flush;
    }
  }
  return result;
}

}  // namespace

void registerFeedbackApi(Router& router, const AppDeps& deps) {
  router.add("POST", "/api/projects/:code/variants/:variantId/comments", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    play_feedback::CommentDraft draft;
    draft.author = author(b);
    draft.revisionId = optStr(b, "revisionId");
    draft.parentId = optStr(b, "parentId");
    draft.playedBuildId = optStr(b, "playedBuildId");
    draft.projectCode = p.at("code");
    draft.variantId = p.at("variantId");
    draft.body = str(b, "body");
    draft.source = std::holds_alternative<play_feedback::AiSummaryAuthor>(draft.author) ? play_feedback::CommentSource::Ai
                                                                                        : play_feedback::CommentSource::CfUi;
    const auto result = play_feedback::postComment(deps, draft);
    return resultResponse(withSignals(deps, result, [](const Comment& c) { return cc_management_feed::StoredFeedback{c, std::nullopt}; }), 201);
  });

  router.add("POST", "/api/projects/:code/variants/:variantId/ratings", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    play_feedback::RateInput input;
    input.projectCode = p.at("code");
    input.variantId = p.at("variantId");
    input.playedBuildId = str(b, "playedBuildId");
    input.rater = str(b, "rater");
    input.scores = numberRecord(b, "scores").value_or(JsRecord<double>{});
    const auto result = play_feedback::rateVariant(deps, input);
    return resultResponse(withSignals(deps, result, [](const Rating& r) { return cc_management_feed::StoredFeedback{std::nullopt, r}; }), 201);
  });

  /**
   * Game debug-screen intake. The game reports the build it runs; Cf admits the post only
   * for Cf Flow projects and only for a build it recorded for that variant and commit.
   */
  router.add("POST", "/api/debug/feedback", [deps](const HttpRequest& req, const RouteParams&) {
    const Json b = readJson(req);
    play_feedback::DebugFeedbackInput input;
    input.body = optStr(b, "body");
    input.scores = numberRecord(b, "scores");
    input.claim.projectCode = str(b, "projectCode");
    input.claim.variantId = str(b, "variantId");
    input.claim.buildId = str(b, "buildId");
    input.claim.commit = str(b, "commit");
    input.player = str(b, "player");
    const auto result = play_feedback::ingestDebugFeedback(deps, input);
    return resultResponse(withSignals(deps, result,
                                      [](const play_feedback::DebugFeedbackResult& stored) {
                                        return cc_management_feed::StoredFeedback{stored.comment, stored.rating};
                                      }),
                          201);
  });
}

}  // namespace conflux::adapters::http
