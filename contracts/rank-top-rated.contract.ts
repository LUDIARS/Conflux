import type { rankTopRatedVariants } from '../src/adoption-decisions/domain/top-rated.ts';
import type { ContractOf } from './contract-types.ts';

export default {
  post: (ranked, input) => {
    if (ranked.length > input.query.limit) return 'more variants than the limit';
    if (ranked.some((entry) => entry.ratingCount < 1 || entry.averageScore < input.query.minScore
      || entry.averageScore > 1 || entry.averageScore < 0)) return 'listed a variant without valid ratings or below the threshold';
    for (let i = 1; i < ranked.length; i++) {
      if ((ranked[i - 1]?.averageScore ?? 0) < (ranked[i]?.averageScore ?? 0)) return 'not sorted by average score';
    }
    return new Set(ranked.map((entry) => entry.variantId)).size === ranked.length || 'a variant was listed twice';
  },
} satisfies ContractOf<typeof rankTopRatedVariants>;
