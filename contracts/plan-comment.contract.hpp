#pragma once
#include <variant>

#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "play-feedback/domain/comment-rules.hpp"

/** C-4: AI organisation stays distinguishable from human originals and cites sources. */
namespace contracts {
inline const auto plan_comment_checks = augur::post_only(
    [](const conflux::Result<conflux::play_feedback::Comment>& result, const conflux::play_feedback::CommentContext&,
       const conflux::play_feedback::CommentDraft& draft, const conflux::play_feedback::CommentStamp&) -> augur::Verdict {
      using namespace conflux::play_feedback;
      if (!result.ok()) return augur::pass();
      const CommentAuthor& a = result.value().author;
      if (std::holds_alternative<AiSummaryAuthor>(draft.author)) {
        const auto* ai = std::get_if<AiSummaryAuthor>(&a);
        return support::holds(ai != nullptr && result.value().source == CommentSource::Ai && !ai->sourceCommentIds.empty(),
                              "AI summary not marked");
      }
      return support::holds(std::holds_alternative<HumanAuthor>(a) && result.value().source != CommentSource::Ai,
                            "human comment marked as AI");
    });
}  // namespace contracts
