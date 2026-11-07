#include "SurvivalRules.h"
#include <algorithm>

namespace {
int clampRound(int round) { return std::max(1, std::min(round, 1000)); }
}

RoundQuota SurvivalRules::quota(int round) {
    int r = clampRound(round);
    int hard = std::min(5, 2 * (r - 1));
    int easy = std::max(0, 6 - 2 * (r - 1));
    return { easy, kRoundSize - easy - hard, hard };
}

int SurvivalRules::damageForRound(int round) {
    return std::min(kMaxDamage, kBaseDamage + kDamageStep * (clampRound(round) - 1));
}

int SurvivalRules::pointsPerCorrect(int round) {
    return kBasePoints * clampRound(round);
}

int SurvivalRules::healAmount(int hp, int maxHp) {
    return std::max(0, std::min(kHealAtCheckpoint, maxHp - hp));
}

RoundSelection SurvivalRules::selectRound(const std::vector<Question>& pool, const std::set<int>& used,
                                          int round, std::mt19937& rng) {
    RoundSelection out;
    if (static_cast<int>(pool.size()) < kRoundSize) {
        out.result.error = "Mode survival butuh minimal " + std::to_string(kRoundSize) +
                           " soal di semua kuis (sekarang " + std::to_string(pool.size()) + ").";
        return out;
    }

    std::vector<Question> fresh;
    for (const auto& q : pool)
        if (!used.count(q.getId())) fresh.push_back(q);

    const std::vector<Question>* source = &fresh;
    if (static_cast<int>(fresh.size()) < kRoundSize) {   // soal baru habis: putar ulang dari awal
        source = &pool;
        out.recycled = true;
    }

    RoundQuota q = quota(round);
    out.result = QuestionSelector::pickByQuota(*source, q.easy, q.normal, q.hard, rng);
    return out;
}