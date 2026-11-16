#include "SurvivalEngine.h"
#include "RunLock.h"
#include "../repositories/ShopRepository.h"
#include <algorithm>

SurvivalEngine::SurvivalEngine(Clock clock, PoolProvider pool)
    : clock_(std::move(clock)), pool_(std::move(pool)) {
    if (!pool_) pool_ = [this] { return questionRepo_.findAll(); };
}

SurvivalEngine::Skill SurvivalEngine::skillOf(int characterId) {
    Skill s;
    if (auto c = charRepo_.findById(characterId)) {
        s.damagePct = c->damagePercent();
        s.pointsPct = c->pointsPercent();
        s.shield = c->hasShield();
        s.heal = c->healOnCorrect();
        s.healEvery = c->healEvery();
    }
    return s;
}

EngineReply SurvivalEngine::fail(int status, const std::string& message) {
    EngineReply r;
    r.status = status;
    r.body = nlohmann::json{{"error", message}};
    return r;
}

// Soal yang sedang ditampilkan. Kunci jawaban TIDAK ikut. Urutan pilihan dari seed tetap.
nlohmann::json SurvivalEngine::questionView(const SurvivalRow& run, const Question& q) {
    auto opts = q.getOptions();
    std::sort(opts.begin(), opts.end(), [](const Option& a, const Option& b) { return a.getId() < b.getId(); });
    std::mt19937 rng(static_cast<unsigned>(run.id) * 1000003u + static_cast<unsigned>(run.round) * 1009u +
                     static_cast<unsigned>(run.pos));
    std::shuffle(opts.begin(), opts.end(), rng);

    long long limitMs = RunEngine::timeLimitSeconds(q.getDifficulty()) * 1000LL;
    long long remaining = std::max(0LL, limitMs - (clock_() - run.startedMs));

    nlohmann::json arr = nlohmann::json::array();
    for (const auto& o : opts) arr.push_back({{"id", o.getId()}, {"option_text", o.getOptionText()}});

    const Skill skill = skillOf(run.characterId);
    return {
        {"round", run.round},
        {"position", run.pos + 1},
        {"total", SurvivalRules::kRoundSize},
        {"damage_per_wrong", SurvivalRules::scaled(SurvivalRules::damageForRound(run.round), skill.damagePct)},
        {"points_per_correct", SurvivalRules::scaled(SurvivalRules::pointsPerCorrect(run.round), skill.pointsPct)},
        {"heal_per_correct", skill.heal},
        {"shield_ready", skill.shield && repo_.wrongInRound(run.id, run.round) == 0},   // perisai Mage utuh di ronde ini
        {"question_id", q.getId()},
        {"question_text", q.getQuestionText()},
        {"image_url", q.getImageUrl().empty() ? nlohmann::json(nullptr) : nlohmann::json(q.getImageUrl())},
        {"difficulty", q.getDifficulty()},
        {"time_limit_sec", limitMs / 1000},
        {"remaining_ms", remaining},
        {"options", arr}
    };
}

nlohmann::json SurvivalEngine::checkpointView(const SurvivalRow& run, int heal) {
    int nextRound = run.round + 1;
    const Skill skill = skillOf(run.characterId);
    return {
        {"round_cleared", run.roundsCleared}, {"banked_points", run.banked}, {"heal", heal}, {"hp", run.hp},
        {"max_hp", run.maxHp}, {"next_round", nextRound},
        {"next_damage_per_wrong", SurvivalRules::scaled(SurvivalRules::damageForRound(nextRound), skill.damagePct)},
        {"next_points_per_correct", SurvivalRules::scaled(SurvivalRules::pointsPerCorrect(nextRound), skill.pointsPct)},
        {"shield", skill.shield}
    };
}

nlohmann::json SurvivalEngine::summary(const SurvivalRow& run, int coinsEarned) const {
    return {
        {"score", run.banked}, {"rounds_cleared", run.roundsCleared}, {"correct_total", run.correctTotal},
        {"reason", run.endReason}, {"coins_earned", coinsEarned}, {"saved", run.userId > 0}
    };
}

// Berhenti di checkpoint: poin terkumpul (banked) menjadi skor dan koin 1:1. Mati: tanpa koin, EXP 50%.
// Hanya pemain yang login; tamu tidak masuk papan skor.
int SurvivalEngine::finish(SurvivalRow& run, const std::string& reason) {
    run.status = "over";
    run.endReason = reason;
    run.pouch = 0;
    if (reason == "dead") run.banked = 0;
    int coins = 0;
    if (run.userId > 0 && run.banked > 0) {
        repo_.saveScore(run.userId, run.playerName, run.banked, run.roundsCleared);
        if (repo_.addCoins(run.userId, run.banked)) coins = run.banked;
    }
    return coins;
}

std::optional<Question> SurvivalEngine::currentQuestion(const SurvivalRow& run) {
    auto ids = repo_.questionIds(run.id, run.round);
    if (run.pos < 0 || run.pos >= static_cast<int>(ids.size())) return std::nullopt;
    return questionRepo_.findById(ids[run.pos]);
}

EngineReply SurvivalEngine::start(const std::string& ownerHash, int userId, const std::string& playerName,
                                  int characterId, std::mt19937& rng) {
    if (repo_.recentCount(ownerHash) >= RunEngine::kMaxStartsPer10Min)
        return fail(429, "Terlalu banyak permainan dimulai. Tunggu beberapa menit.");
    auto character = charRepo_.findById(characterId);
    if (!character) return fail(400, "Karakter tidak ditemukan.");
    if (!ShopRepository().canUseCharacter(userId, character->getType()))
        return fail(403, "Karakter ini dibeli dulu di toko.");

    auto sel = SurvivalRules::selectRound(pool_(), {}, 1, rng);
    if (!sel.result.ok) return fail(400, sel.result.error);

    SurvivalRow run;
    run.ownerHash = ownerHash;
    run.userId = userId;
    run.playerName = playerName.empty() ? "Adventurer" : playerName;
    run.characterId = characterId;
    run.maxHp = run.hp = character->getHp();
    run.startedMs = clock_();

    std::vector<int> ids;
    for (const auto& q : sel.result.questions) ids.push_back(q.getId());
    if (!repo_.create(run, ids)) return fail(500, "Gagal memulai permainan.");

    auto first = questionRepo_.findById(ids.front());
    if (!first) return fail(500, "Soal tidak ditemukan.");

    EngineReply r;
    r.status = 201;
    r.body = {
        {"run_id", run.id}, {"hp", run.hp}, {"max_hp", run.maxHp}, {"character", character->toJson()},
        {"question", questionView(run, *first)}
    };
    return r;
}

EngineReply SurvivalEngine::state(const std::string& ownerHash, int runId) {
    auto run = repo_.find(runId);
    if (!run || run->ownerHash != ownerHash) return fail(404, "Permainan tidak ditemukan.");

    EngineReply r;
    r.body = {
        {"run_id", run->id}, {"status", run->status}, {"round", run->round}, {"hp", run->hp},
        {"max_hp", run->maxHp}, {"pouch_points", run->pouch}, {"banked_points", run->banked},
        {"character_id", run->characterId}
    };
    if (run->status == "active") {
        auto q = currentQuestion(*run);
        if (!q) return fail(500, "Soal tidak ditemukan.");
        r.body["question"] = questionView(*run, *q);
    } else if (run->status == "checkpoint") {
        r.body["checkpoint"] = checkpointView(*run, 0);
    } else {
        r.body["summary"] = summary(*run, 0);
    }
    return r;
}

EngineReply SurvivalEngine::answer(const std::string& ownerHash, int runId, int position, int optionId) {
    std::lock_guard<std::mutex> lock(runLock(runId));
    auto found = repo_.find(runId);
    if (!found || found->ownerHash != ownerHash) return fail(404, "Permainan tidak ditemukan.");
    SurvivalRow run = *found;
    if (run.status == "over") return fail(409, "Permainan ini sudah selesai.");
    if (run.status != "active") return fail(409, "Lanjutkan ke ronde berikutnya atau berhenti dulu.");
    if (position != run.pos + 1) return fail(409, "Soal yang dijawab bukan soal yang sedang aktif.");

    auto q = currentQuestion(run);
    if (!q) return fail(500, "Soal tidak ditemukan.");

    int correctId = 0;
    std::string correctText;
    bool belongs = (optionId == 0);
    for (const auto& o : q->getOptions()) {
        if (o.getIsCorrect()) { correctId = o.getId(); correctText = o.getOptionText(); }
        if (o.getId() == optionId) belongs = true;
    }
    if (!belongs) return fail(400, "Pilihan jawaban bukan milik soal ini.");

    long long limitMs = RunEngine::timeLimitSeconds(q->getDifficulty()) * 1000LL;
    bool timedOut = (clock_() - run.startedMs) > limitMs + RunEngine::kGraceMs;
    bool correct = !timedOut && optionId != 0 && optionId == correctId;

    int answeredRound = run.round;
    int gained = 0, damage = 0, healed = 0;
    bool shieldBroken = false;
    std::string hitAnimation = "none";
    const Skill skill = skillOf(run.characterId);
    if (correct) {
        gained = SurvivalRules::scaled(SurvivalRules::pointsPerCorrect(run.round), skill.pointsPct);
        run.pouch += gained;
        run.correctTotal++;
        if (skill.healEvery > 0 && run.correctTotal % skill.healEvery == 0) {   // skill Angel: pulih tiap N jawaban benar, tidak melebihi HP maksimal
            healed = std::max(0, std::min(skill.heal, run.maxHp - run.hp));
            run.hp += healed;
        }
    } else if (skill.shield && repo_.wrongInRound(run.id, run.round) == 0) {
        shieldBroken = true;   // skill Mage: perisai menahan serangan pertama yang salah di ronde ini, HP tetap
    } else {
        auto character = charRepo_.findById(run.characterId);
        if (character) {
            damage = std::min(run.hp, character->takeDamage(
                SurvivalRules::scaled(SurvivalRules::damageForRound(run.round), skill.damagePct)));
            hitAnimation = character->getHitAnimation();
        }
        run.hp -= damage;
    }
    repo_.saveAnswer(run.id, run.round, run.pos, optionId, correct);
    run.pos++;

    EngineReply r;
    r.body = {
        {"is_correct", correct}, {"timed_out", timedOut},
        {"correct_option_id", correctId}, {"correct_option_text", correctText},
        {"damage_taken", damage}, {"heal_gained", healed}, {"shield_broken", shieldBroken}, {"hp_after", run.hp}, {"hit_animation", hitAnimation},
        {"points_gained", gained}, {"round", answeredRound}
    };

    int coins = 0;
    if (run.hp <= 0) {
        const int lost = run.banked + run.pouch;
        coins = finish(run, "dead");
        const int exp = lost / 2;   // mati: tanpa koin, EXP level 50% (dibulatkan ke bawah), selalu masuk leaderboard (skor boleh 0)
        if (run.userId > 0) repo_.saveScore(run.userId, run.playerName, exp, run.roundsCleared);
        r.body["finished"] = true;
        r.body["summary"] = summary(run, coins);
        r.body["summary"]["lost_points"] = lost;
        r.body["summary"]["exp_earned"] = exp;
    } else if (run.pos >= SurvivalRules::kRoundSize) {
        run.banked += run.pouch;
        run.pouch = 0;
        run.roundsCleared++;
        int heal = SurvivalRules::healAmount(run.hp, run.maxHp);
        run.hp += heal;
        run.status = "checkpoint";
        r.body["finished"] = false;
        r.body["checkpoint"] = checkpointView(run, heal);
    } else {
        run.startedMs = clock_();
        auto nextQ = currentQuestion(run);
        if (!nextQ) return fail(500, "Soal berikutnya tidak ditemukan.");
        r.body["finished"] = false;
        r.body["next_question"] = questionView(run, *nextQ);
    }
    r.body["status"] = run.status;
    r.body["pouch_points"] = run.pouch;
    r.body["banked_points"] = run.banked;
    r.body["correct_total"] = run.correctTotal;
    repo_.saveProgress(run);
    return r;
}

EngineReply SurvivalEngine::next(const std::string& ownerHash, int runId, std::mt19937& rng) {
    std::lock_guard<std::mutex> lock(runLock(runId));
    auto found = repo_.find(runId);
    if (!found || found->ownerHash != ownerHash) return fail(404, "Permainan tidak ditemukan.");
    SurvivalRow run = *found;
    if (run.status != "checkpoint") return fail(409, "Belum berada di checkpoint.");

    int round = run.round + 1;
    auto sel = SurvivalRules::selectRound(pool_(), repo_.usedQuestionIds(run.id), round, rng);
    if (!sel.result.ok) return fail(500, sel.result.error);

    std::vector<int> ids;
    for (const auto& q : sel.result.questions) ids.push_back(q.getId());
    if (!repo_.addRound(run.id, round, ids)) return fail(500, "Gagal menyiapkan ronde berikutnya.");

    run.round = round;
    run.pos = 0;
    run.status = "active";
    run.startedMs = clock_();
    auto first = questionRepo_.findById(ids.front());
    if (!first) return fail(500, "Soal tidak ditemukan.");
    repo_.saveProgress(run);

    EngineReply r;
    r.body = {
        {"run_id", run.id}, {"status", run.status}, {"round", run.round}, {"hp", run.hp}, {"max_hp", run.maxHp},
        {"banked_points", run.banked}, {"recycled", sel.recycled}, {"question", questionView(run, *first)}
    };
    return r;
}

EngineReply SurvivalEngine::stop(const std::string& ownerHash, int runId) {
    std::lock_guard<std::mutex> lock(runLock(runId));
    auto found = repo_.find(runId);
    if (!found || found->ownerHash != ownerHash) return fail(404, "Permainan tidak ditemukan.");
    SurvivalRow run = *found;
    if (run.status != "checkpoint") return fail(409, "Berhenti hanya bisa di checkpoint.");

    int coins = finish(run, "stopped");
    repo_.saveProgress(run);
    EngineReply r;
    r.body = {{"status", run.status}, {"finished", true}, {"summary", summary(run, coins)}};
    return r;
}
