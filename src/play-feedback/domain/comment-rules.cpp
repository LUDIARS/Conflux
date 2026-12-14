#include "play-feedback/domain/comment-rules.hpp"

#include <algorithm>
#include <functional>
#include <set>

#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:9b753a85 */
#include "../../../contracts/plan-comment.contract.hpp" /* augur-inject:contract-predicate:bd3d8ba3 */

namespace conflux::play_feedback {

Result<PlayedBuildRef> bindPlayedBuild(const VariantFacts& variant, const std::optional<BuildFacts>& build) {
  if (!build || build->projectCode != variant.projectCode) {
    return fail("build_not_found", "プレイしたビルドがこのプロジェクトにありません");
  }
  if (build->variantId != variant.id) return fail("build_mismatch", "プレイしたビルドは別の亜流のものです");
  return PlayedBuildRef{build->id, build->commit};
}

Result<Comment> planComment(const CommentContext& ctx, const CommentDraft& draft, const CommentStamp& stamp) { return ::augur::invoke_observed(::augur::ContractSpec{"C-4", "d27b5b74", "src/play-feedback/domain/comment-rules.cpp:19"}, contracts::plan_comment_checks, [&]() -> Result<Comment> { /* augur-inject:contract-wrap:d27b5b74 */
  if (ctx.variant.projectCode != draft.projectCode || ctx.variant.id != draft.variantId) {
    return fail("variant_not_found", "投稿先の亜流がこのプロジェクトにありません");
  }
  std::string body = jsTrim(draft.body);
  if (body.empty()) return fail("empty_comment", "コメントが空です");
  if (utf16Length(body) > MAX_COMMENT_LENGTH) {
    return fail("comment_too_long", "コメントは " + std::to_string(MAX_COMMENT_LENGTH) + " 文字以内です");
  }

  const auto* human = std::get_if<HumanAuthor>(&draft.author);
  if (human != nullptr && jsTrim(human->name).empty()) {
    return fail("missing_author", "投稿者名を入力してください");
  }
  if (const auto* ai = std::get_if<AiSummaryAuthor>(&draft.author)) {
    if (draft.source != CommentSource::Ai) return fail("invalid_source", "AI による整理は source=ai で投稿してください");
    const auto& cited = ai->sourceCommentIds;
    if (cited.empty()) return fail("missing_sources", "AI による整理は元のコメントを 1 件以上参照してください");
    const bool valid = std::all_of(cited.begin(), cited.end(), [&](const std::string& id) {
      return std::any_of(ctx.sources.begin(), ctx.sources.end(), [&](const Comment& c) {
        return c.id == id && c.projectCode == draft.projectCode && std::holds_alternative<HumanAuthor>(c.author);
      });
    });
    if (!valid) return fail("invalid_sources", "AI による整理の参照先は同じプロジェクトの人間のコメントに限ります");
  } else if (draft.source == CommentSource::Ai) {
    return fail("invalid_source", "人間の投稿に source=ai は使えません");
  }

  if (draft.parentId && !draft.parentId->empty()) {
    const auto& parent = ctx.parent;
    if (!parent || parent->id != *draft.parentId || parent->variantId != draft.variantId) {
      return fail("parent_mismatch", "返信先のコメントが同じ亜流にありません");
    }
  }

  std::optional<PlayedBuildRef> playedBuild;
  if (draft.playedBuildId && !draft.playedBuildId->empty()) {
    const bool sameBuild = ctx.build && ctx.build->id == *draft.playedBuildId;
    auto bound = bindPlayedBuild(ctx.variant, sameBuild ? ctx.build : std::nullopt);
    if (!bound) return bound.failure();
    playedBuild = bound.value();
  }

  Comment comment;
  comment.id = stamp.id;
  comment.projectCode = draft.projectCode;
  comment.tideId = ctx.variant.tideId;
  comment.variantId = ctx.variant.id;
  if (draft.revisionId && !draft.revisionId->empty()) comment.revisionId = draft.revisionId;
  if (draft.parentId && !draft.parentId->empty()) comment.parentId = draft.parentId;
  comment.author = draft.author;
  comment.body = std::move(body);
  comment.source = draft.source;
  comment.playedBuild = playedBuild;
  comment.createdAt = stamp.at;
  return comment;
}, ctx, draft, stamp); /* augur-inject:contract-end:d27b5b74 */ }

std::vector<CommentThread> buildThreads(const std::vector<Comment>& comments) {
  std::vector<const Comment*> sorted;
  for (const auto& c : comments) sorted.push_back(&c);
  std::stable_sort(sorted.begin(), sorted.end(), [](const Comment* a, const Comment* b) { return utf16Less(a->createdAt, b->createdAt); });
  std::set<std::string> ids;
  for (const auto* c : sorted) ids.insert(c->id);
  std::function<std::vector<CommentThread>(const std::string*)> childrenOf = [&](const std::string* parentId) {
    std::vector<CommentThread> out;
    for (const auto* c : sorted) {
      const bool match = parentId == nullptr ? (!c->parentId || c->parentId->empty() || ids.count(*c->parentId) == 0)
                                             : (c->parentId && *c->parentId == *parentId);
      if (match) out.push_back(CommentThread{*c, childrenOf(&c->id)});
    }
    return out;
  };
  return childrenOf(nullptr);
}

void to_json(Json& j, const CommentThread& v) {
  j = Json::object();
  j["comment"] = v.comment;
  j["replies"] = v.replies;
}

}  // namespace conflux::play_feedback
