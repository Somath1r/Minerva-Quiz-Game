#pragma once
#ifndef SURVIVAL_REPOSITORY_H
#define SURVIVAL_REPOSITORY_H

#include <optional>
#include <set>
#include <string>
#include <vector>
#include "../db.h"

// =========================================================================
// REPOSITORY: SurvivalRepository
// Menyimpan permainan survival yang berjalan (survival_runs), soal tiap ronde
// (survival_questions), skor survival (survival_scores), dan dompet koin (wallets).
// =========================================================================

struct SurvivalRow {
    int id = 0;
    std::string ownerHash;
    int userId = 0;                  // 0 = tamu
    std::string playerName;
    int characterId = 0;
    int maxHp = 100;
    int hp = 100;
    int round = 1;
    int pos = 0;                     // indeks soal di ronde ini (mulai 0)
    int pouch = 0;                   // poin ronde ini yang belum aman
    int banked = 0;                  // poin yang sudah aman (checkpoint)
    int roundsCleared = 0;
    int correctTotal = 0;
    std::string status = "active";   // active | checkpoint | over
    std::string endReason;           // dead | stopped (kosong selama belum selesai)
    long long startedMs = 0;
};

struct SurvivalScoreRow {
    std::string playerName;
    int score = 0;
    int roundsCleared = 0;
    std::string frame = "polos";
};

class SurvivalRepository {
public:
    bool create(SurvivalRow& run, const std::vector<int>& firstRoundIds);   // mengisi run.id
    std::optional<SurvivalRow> find(int id);
    int recentCount(const std::string& ownerHash);   // permainan yang dimulai 10 menit terakhir
    std::vector<int> questionIds(int runId, int round);                     // urut sesuai posisi
    std::set<int> usedQuestionIds(int runId);                               // semua soal yang pernah keluar
    bool addRound(int runId, int round, const std::vector<int>& ids);
    bool saveProgress(const SurvivalRow& run);
    bool saveAnswer(int runId, int round, int pos, int optionId, bool correct);
    int wrongInRound(int runId, int round);   // jawaban salah yang sudah tersimpan di ronde ini

    bool saveScore(int userId, const std::string& playerName, int score, int roundsCleared);
    std::vector<SurvivalScoreRow> topScores(int limit);
    bool addCoins(int userId, int amount);
    int coins(int userId);
    // Tambah (atau kurangi, nilai negatif) koin dan poin bonus. Koin tidak pernah di bawah 0.
    bool grant(int userId, int coinsDelta, int pointsDelta);
    // Total poin seumur hidup: skor klasik (game_sessions) + skor survival (survival_scores)
    long long totalPoints(int userId);
};

#endif // SURVIVAL_REPOSITORY_H
