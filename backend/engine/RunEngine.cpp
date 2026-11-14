#include "RunEngine.h"
#include <algorithm>
#include <chrono>
#include "QuestionSelector.h"
#include "RunLock.h"
#include "../repositories/ShopRepository.h"
#include "../repositories/SurvivalRepository.h"

long long RunEngine::systemNowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

int RunEngine::timeLimitSeconds(const std::string& difficulty) {
    if (difficulty == "easy") return 20;
    if (difficulty == "hard") return 45;
    return 30;
}

EngineReply RunEngine::fail(int status, const std::string& message) {
    EngineReply r;
    r.status = status;
    r.body = nlohmann::json{{"error", message}};
    return r;
}

// Soal yang sedang ditampilkan. Kunci jawaban TIDAK ikut. Urutan pilihan dibuat
// dari seed tetap (run + posisi), jadi sama persis saat halaman dimuat ulang.
nlohmann::json RunEngine::questionView(const RunRow& run, const Question& q) const {
    auto opts = q.getOptions();
    // Urutkan dulu supaya hasil acak sama, apa pun urutan asal pilihannya.
    std::sort(opts.begin(), opts.end(), [](const Option& a, const Option& b) { return a.getId() < b.getId(); });
    std::mt19937 rng(static_cast<unsigned>(run.id) * 1000003u + static_cast<unsigned>(run.pos));
    std::shuffle(opts.begin(), opts.end(), rng);

    long long limitMs = timeLimitSeconds(q.getDifficulty()) * 1000LL;
    long long remaining = std::max(0LL, limitMs - (clock_() - run.startedMs));

    nlohmann::json arr = nlohmann::json::array();
    for (const auto& o : opts) arr.push_back({{"id", o.getId()}, {"option_text", o.getOptionText()}});

    return {
        {"position", run.pos + 1},
        {"total", run.total},
        {"question_id", q.getId()},
        {"question_text", q.getQuestionText()},
        {"image_url", q.getImageUrl().empty() ? nlohmann::json(nullptr) : nlohmann::json(q.getImageUrl())},
        {"difficulty", q.getDifficulty()},
        {"time_limit_sec", limitMs / 1000},
        {"remaining_ms", remaining},
        {"options", arr}
    };
}

EngineReply RunEngine::start(const std::string& ownerHash, int userId, const std::string& playerName,
                             int quizId, int characterId, int count, std::mt19937& rng) {
    if (runRepo_.recentCount(ownerHash) >= kMaxStartsPer10Min) return fail(429, "Terlalu banyak permainan dimulai. Tunggu beberapa menit.");
    if (!QuestionSelector::isAllowedCount(count)) return fail(400, "Jumlah soal harus 10, 15, 20, atau 30.");
    if (!quizRepo_.findById(quizId)) return fail(404, "Kuis tidak ditemukan.");
    auto character = charRepo_.findById(characterId);
    if (!character) return fail(400, "Karakter tidak ditemukan.");
    if (!ShopRepository().canUseCharacter(userId, character->getType()))
        return fail(403, "Karakter ini dibeli dulu di toko.");

    auto sel = QuestionSelector::select(questionRepo_.findByQuizId(quizId), count, rng);
    if (!sel.ok) return fail(400, sel.error);

    RunRow run;
    run.ownerHash = ownerHash;
    run.userId = userId;
    run.playerName = playerName.empty() ? "Adventurer" : playerName;
    run.quizId = quizId;
    run.characterId = characterId;
    run.total = count;
    run.hp = character->getHp();
    run.damagePerWrong = (run.hp + count - 1) / count;   // dibulatkan ke atas: semua salah = HP habis
    run.startedMs = clock_();

    std::vector<int> ids;
    for (const auto& q : sel.questions) ids.push_back(q.getId());
    if (!runRepo_.create(run, ids)) return fail(500, "Gagal memulai permainan.");

    EngineReply r;
    r.status = 201;
    r.body = {
        {"run_id", run.id},
        {"hp", run.hp},
        {"max_hp", character->maxHp()},
        {"total", run.total},
        {"damage_per_wrong", run.damagePerWrong},
        {"character", character->toJson()},
        {"question", questionView(run, sel.questions.front())}
    };
    return r;
}

int RunEngine::maxHpOf(int characterId) {
    auto c = charRepo_.findById(characterId);
    return c ? c->maxHp() : 100;
}

EngineReply RunEngine::state(const std::string& ownerHash, int runId) {
    auto run = runRepo_.find(runId);
    if (!run || run->ownerHash != ownerHash) return fail(404, "Permainan tidak ditemukan.");

    EngineReply r;
    r.body = {
        {"run_id", run->id}, {"status", run->status}, {"hp", run->hp}, {"max_hp", maxHpOf(run->characterId)}, {"total", run->total},
        {"correct_count", run->correct}, {"damage_per_wrong", run->damagePerWrong}, {"quiz_id", run->quizId}
    };
    if (run->status == "active") {
        auto ids = runRepo_.questionIds(run->id);
        auto q = run->pos < static_cast<int>(ids.size()) ? questionRepo_.findById(ids[run->pos]) : std::nullopt;
        if (!q) return fail(500, "Soal tidak ditemukan.");
        r.body["question"] = questionView(*run, *q);
    }
    return r;
}

EngineReply RunEngine::answer(const std::string& ownerHash, int runId, int position, int optionId) {
    std::lock_guard<std::mutex> lock(runLock(runId));
    auto found = runRepo_.find(runId);
    if (!found || found->ownerHash != ownerHash) return fail(404, "Permainan tidak ditemukan.");
    RunRow run = *found;
    if (run.status != "active") return fail(409, "Permainan ini sudah selesai.");
    if (position != run.pos + 1) return fail(409, "Soal yang dijawab bukan soal yang sedang aktif.");

    auto ids = runRepo_.questionIds(run.id);
    auto q = run.pos < static_cast<int>(ids.size()) ? questionRepo_.findById(ids[run.pos]) : std::nullopt;
    if (!q) return fail(500, "Soal tidak ditemukan.");

    int correctId = 0;
    std::string correctText, chosenText;
    bool belongs = (optionId == 0);
    for (const auto& o : q->getOptions()) {
        if (o.getIsCorrect()) { correctId = o.getId(); correctText = o.getOptionText(); }
        if (o.getId() == optionId) { belongs = true; chosenText = o.getOptionText(); }
    }
    if (!belongs) return fail(400, "Pilihan jawaban bukan milik soal ini.");

    // Waktu dicek di server. Lewat batas + toleransi = salah, apa pun yang dikirim klien.
    long long limitMs = timeLimitSeconds(q->getDifficulty()) * 1000LL;
    bool timedOut = (clock_() - run.startedMs) > limitMs + kGraceMs;
    bool correct = !timedOut && optionId != 0 && optionId == correctId;

    std::string hitAnimation = "none";
    int damage = 0, healed = 0;
    if (correct) {
        run.correct++;
        if (auto character = charRepo_.findById(run.characterId)) {   // skill Angel: pulih tiap jawaban benar, tidak melebihi HP maksimal
            healed = std::max(0, std::min(character->healOnCorrect(), character->maxHp() - run.hp));
            run.hp += healed;
        }
    } else {
        // Karakter baru (HP penuh) hanya dipakai untuk menghitung damage dan animasi (polimorfik).
        auto character = charRepo_.findById(run.characterId);
        if (character) {
            damage = std::min(run.hp, character->takeDamage(run.damagePerWrong));
            hitAnimation = character->getHitAnimation();
        }
        run.hp -= damage;
    }
    runRepo_.saveAnswer(run.id, run.pos, optionId, correct);

    run.pos++;
    bool finished = false;
    if (run.hp <= 0) { run.status = "lost"; finished = true; }
    else if (run.pos >= run.total) { run.status = "won"; finished = true; }
    else run.startedMs = clock_();

    EngineReply r;
    r.body = {
        {"is_correct", correct}, {"timed_out", timedOut},
        {"correct_option_id", correctId}, {"correct_option_text", correctText},
        {"damage_taken", damage}, {"heal_gained", healed}, {"hp_after", run.hp}, {"hit_animation", hitAnimation},
        {"status", run.status}, {"correct_count", run.correct}, {"finished", finished}
    };

    if (finished) {
        int score = run.correct * 100 / run.total;
        GameSession session(0, run.quizId, run.characterId, run.playerName, run.hp, score);
        session.setUserId(run.userId);
        if (sessionRepo_.save(session)) {
            for (const auto& a : runRepo_.answers(run.id))
                if (a.answered) sessionRepo_.saveSessionAnswer(session.getId(), a.questionId, a.optionId, a.correct);
            r.body["session_id"] = session.getId();
        }
        // Pemain yang login mendapat koin dari skor klasik (tamu tidak punya dompet).
        int coins = 0;
        if (run.userId > 0 && score >= kClassicPointsPerCoin) {
            coins = score / kClassicPointsPerCoin;
            if (!SurvivalRepository().addCoins(run.userId, coins)) coins = 0;
        }
        r.body["score"] = score;
        r.body["coins_earned"] = coins;
        r.body["saved"] = run.userId > 0;
        r.body["final_hp"] = run.hp;
    } else {
        auto next = questionRepo_.findById(ids[run.pos]);
        if (!next) return fail(500, "Soal berikutnya tidak ditemukan.");
        r.body["next_question"] = questionView(run, *next);
    }
    runRepo_.saveProgress(run);
    return r;
}
