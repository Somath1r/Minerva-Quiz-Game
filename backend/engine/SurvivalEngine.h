#pragma once
#ifndef SURVIVAL_ENGINE_H
#define SURVIVAL_ENGINE_H

#include <functional>
#include <random>
#include <string>
#include <vector>
#include "RunEngine.h"
#include "SurvivalRules.h"
#include "../repositories/SurvivalRepository.h"

// =========================================================================
// CLASS & ABSTRAKSI: SurvivalEngine
// Menjalankan mode survival di server: mulai, jawab, lanjut ke ronde berikutnya
// (setelah checkpoint), dan berhenti. Aturan angka ada di SurvivalRules.
// Damage tetap lewat objek Character (polimorfisme), waktu lewat jam yang bisa disuntikkan.
// =========================================================================

class SurvivalEngine {
public:
    using Clock = std::function<long long()>;
    using PoolProvider = std::function<std::vector<Question>()>;   // semua soal (tanpa pilihan)

    // pool bawaan: semua soal di semua kuis. Tes boleh menyuntikkan pool sendiri.
    explicit SurvivalEngine(Clock clock = RunEngine::systemNowMs, PoolProvider pool = nullptr);

    EngineReply start(const std::string& ownerHash, int userId, const std::string& playerName,
                      int characterId, std::mt19937& rng);
    EngineReply state(const std::string& ownerHash, int runId);
    EngineReply answer(const std::string& ownerHash, int runId, int position, int optionId);
    EngineReply next(const std::string& ownerHash, int runId, std::mt19937& rng);   // dari checkpoint ke ronde berikutnya
    EngineReply stop(const std::string& ownerHash, int runId);                      // berhenti di checkpoint
    void setDodgeRoll(std::function<int()> roll) { roll_ = std::move(roll); }       // Undian peluang menghindar (0..99). Tes menyuntikkan nilai tetap.

private:
    struct Skill { int damagePct = 100, pointsPct = 100, dodgePct = 0; };
    Skill skillOf(int characterId);   // skill pasif karakter (polimorfisme)
    nlohmann::json questionView(const SurvivalRow& run, const Question& q);
    nlohmann::json checkpointView(const SurvivalRow& run, int heal);
    nlohmann::json summary(const SurvivalRow& run, int coinsEarned) const;
    int finish(SurvivalRow& run, const std::string& reason);   // simpan skor + koin, mengembalikan koin yang didapat
    std::optional<Question> currentQuestion(const SurvivalRow& run);
    static EngineReply fail(int status, const std::string& message);

    Clock clock_;
    PoolProvider pool_;
    CharacterRepository charRepo_;
    QuestionRepository questionRepo_;
    SurvivalRepository repo_;
    std::function<int()> roll_;
};

#endif // SURVIVAL_ENGINE_H
