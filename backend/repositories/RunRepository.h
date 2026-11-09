#pragma once
#ifndef RUN_REPOSITORY_H
#define RUN_REPOSITORY_H

#include <optional>
#include <string>
#include <vector>
#include "../db.h"

// =========================================================================
// REPOSITORY: RunRepository
// Menyimpan satu permainan klasik yang sedang berjalan (tabel game_runs)
// beserta urutan soalnya (run_questions). Semua keadaan permainan ada di
// server, jadi browser tidak bisa mengubah HP, urutan, atau waktu.
// =========================================================================

struct RunRow {
    int id = 0;
    std::string ownerHash;       // hash token sesi: pemilik permainan (tamu juga punya)
    int userId = 0;              // 0 = tamu
    std::string playerName;
    int quizId = 0;
    int characterId = 0;
    int total = 0;
    int hp = 100;
    int damagePerWrong = 0;
    int correct = 0;
    int pos = 0;                 // indeks soal yang sedang ditunggu jawabannya (mulai 0)
    std::string status = "active";   // active | won | lost
    long long startedMs = 0;     // kapan soal sekarang ditampilkan (ms sejak epoch)
};

struct RunAnswerRow {
    int pos = 0;
    int questionId = 0;
    int optionId = 0;            // 0 = tidak menjawab atau waktu habis
    bool correct = false;
    bool answered = false;
};

class RunRepository {
public:
    bool create(RunRow& run, const std::vector<int>& questionIds);   // mengisi run.id
    int recentCount(const std::string& ownerHash);                   // permainan yang dimulai 10 menit terakhir
    std::optional<RunRow> find(int id);
    std::vector<int> questionIds(int runId);                         // urut sesuai posisi
    bool saveProgress(const RunRow& run);
    bool saveAnswer(int runId, int pos, int optionId, bool correct);
    std::vector<RunAnswerRow> answers(int runId);
};

#endif // RUN_REPOSITORY_H