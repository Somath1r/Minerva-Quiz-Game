#pragma once
#ifndef SURVIVAL_RULES_H
#define SURVIVAL_RULES_H

#include <random>
#include <set>
#include <vector>
#include "QuestionSelector.h"

struct RoundQuota {
    int easy;
    int normal;
    int hard;
};

struct RoundSelection {
    SelectionResult result;
    bool recycled = false;   // true: soal yang belum pernah keluar kurang dari 10, jadi semua soal dipakai lagi
};

class SurvivalRules {
public:
    static constexpr int kRoundSize = 10;
    static constexpr int kHealAtCheckpoint = 5; //pulih 5 hp saat checkpoint
    static constexpr int kBaseDamage = 10;
    static constexpr int kDamageStep = 2;
    static constexpr int kMaxDamage = 20;
    static constexpr int kBasePoints = 10;

    static RoundQuota quota(int round);              // ronde 1: 6/4/0, ronde 2: 4/4/2, ronde 3: 2/4/4, ronde 4+: 0/5/5
    static int scaled(int base, int percent) { return (base * percent + 50) / 100; }   // pembulatan ke bilangan bulat terdekat
    static int damageForRound(int round);          // 10, 12, 14, ... maksimal 20
    static int pointsPerCorrect(int round);          // 10 x ronde
    static int healAmount(int hp, int maxHp);        // pulih 5 hp, tidak melebihi HP maksimal

    static RoundSelection selectRound(const std::vector<Question>& pool, const std::set<int>& used,
                                      int round, std::mt19937& rng);
};

#endif // SURVIVAL_RULES_H