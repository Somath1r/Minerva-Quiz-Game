#pragma once
#ifndef RUN_ENGINE_H
#define RUN_ENGINE_H

#include <functional>
#include <random>
#include <string>
#include "../include/nlohmann/json.hpp"
#include "../repositories/CharacterRepository.h"
#include "../repositories/QuestionRepository.h"
#include "../repositories/QuizRepository.h"
#include "../repositories/RunRepository.h"
#include "../repositories/SessionRepository.h"

// =========================================================================
// CLASS & ABSTRAKSI: RunEngine
// Menjalankan satu permainan klasik di server: mulai (pilih soal), jawab
// satu per satu (benar/salah, damage, waktu), dan selesai (simpan skor).
// Waktu dipegang server lewat jam yang bisa disuntikkan (untuk tes).
// POLIMORFISME: damage dan animasi lewat objek Character (Knight/Archer/Mage).
// Setiap method mengembalikan status HTTP + isi JSON, jadi handler tinggal meneruskan.
// =========================================================================

struct EngineReply {
    int status = 200;
    nlohmann::json body;
};

class RunEngine {
public:
    using Clock = std::function<long long()>;   // milidetik sejak epoch

    static long long systemNowMs();
    static int timeLimitSeconds(const std::string& difficulty);   // 20 / 30 / 45
    static constexpr long long kGraceMs = 2000;                   // toleransi jaringan
    static constexpr int kClassicPointsPerCoin = 2;               // skor klasik dibagi ini = koin
    static constexpr int kClassicHp = 100;                        // HP awal klasik sama untuk semua karakter (skill HP Demon hanya di survival)
    static constexpr int kMaxStartsPer10Min = 30;

    explicit RunEngine(Clock clock = systemNowMs) : clock_(std::move(clock)) {}

    EngineReply start(const std::string& ownerHash, int userId, const std::string& playerName,
                      int quizId, int characterId, int count, std::mt19937& rng);
    EngineReply state(const std::string& ownerHash, int runId);
    // position = nomor soal (mulai 1) yang dijawab klien; optionId 0 = tidak menjawab / waktu habis
    EngineReply answer(const std::string& ownerHash, int runId, int position, int optionId);

private:
    nlohmann::json questionView(const RunRow& run, const Question& q) const;
    static EngineReply fail(int status, const std::string& message);
    int maxHpOf(int characterId);   // HP penuh karakter (100, Demon 125)

    Clock clock_;
    CharacterRepository charRepo_;
    QuestionRepository questionRepo_;
    QuizRepository quizRepo_;
    RunRepository runRepo_;
    SessionRepository sessionRepo_;
};

#endif // RUN_ENGINE_H
