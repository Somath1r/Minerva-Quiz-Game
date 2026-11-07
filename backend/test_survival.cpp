#include <ctime>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include "config.h"
#include "db.h"
#include "engine/SurvivalEngine.h"
#include "repositories/AuthSchema.h"
#include "repositories/OptionRepository.h"

// Tes mesin survival (memakai MySQL, dilewati otomatis bila tidak aktif).
// Memakai kuis sementara, pengguna sementara, dan jam palsu; semuanya dihapus di akhir.
static int g_failed = 0;
static int g_passed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) { ++g_passed; }                                                \
        else { ++g_failed; std::cerr << "  [GAGAL] " #cond "  (baris " << __LINE__ << ")" << std::endl; } \
    } while (0)

static long long g_now = 5000000;

static int correctOptionOf(int questionId) {
    OptionRepository repo;
    for (const auto& o : repo.findByQuestionId(questionId)) if (o.getIsCorrect()) return o.getId();
    return 0;
}
static int wrongOptionOf(int questionId) {
    OptionRepository repo;
    for (const auto& o : repo.findByQuestionId(questionId)) if (!o.getIsCorrect()) return o.getId();
    return 0;
}

// Memainkan satu ronde sampai checkpoint atau mati. mode: 'c' benar semua, 'w' salah semua.
// difficulties diisi tingkat tiap soal yang tampil.
static nlohmann::json playRound(SurvivalEngine& eng, const std::string& owner, int runId, nlohmann::json q,
                                char mode, std::map<std::string, int>* difficulties = nullptr) {
    nlohmann::json last;
    for (int guard = 0; guard < 60; ++guard) {
        if (difficulties) (*difficulties)[q["difficulty"].get<std::string>()]++;
        int qid = q["question_id"];
        int opt = mode == 'c' ? correctOptionOf(qid) : wrongOptionOf(qid);
        auto r = eng.answer(owner, runId, q["position"], opt);
        last = r.body;
        if (r.status != 200) return last;
        if (last.contains("next_question")) { q = last["next_question"]; continue; }
        return last;   // checkpoint atau selesai
    }
    return last;
}

// Salah semua sampai mati (karakter yang menerima damage kecil bisa melewati beberapa checkpoint dulu).
static nlohmann::json playToDeath(SurvivalEngine& eng, const std::string& owner, int runId, nlohmann::json q,
                                  std::mt19937& rng) {
    auto last = playRound(eng, owner, runId, q, 'w');
    for (int guard = 0; guard < 20 && last["finished"] == false && last["status"] == "checkpoint"; ++guard) {
        auto nx = eng.next(owner, runId, rng);
        last = playRound(eng, owner, runId, nx.body["question"], 'w');
    }
    return last;
}

static int execInsertId(const std::string& sql, const std::string& name) {
    auto st = QuizGame::Database::getInstance().prepare(sql);
    st->bindString(1, name);
    return st->execute() ? st->getLastInsertId() : 0;
}

int main() {
    auto& cfg = QuizGame::ConfigManager::getInstance();
    cfg.loadFromFile("config.json");
    QuizGame::Database::getInstance().initialize(cfg.getDbConfig());
    if (QuizGame::Database::getInstance().isUsingFallback() || !AuthSchema::ensure()) {
        std::cout << "[SKIP] Tes survival dilewati (MySQL tidak aktif)." << std::endl;
        return 0;
    }
    std::cout << "=== TES MESIN SURVIVAL ===" << std::endl;

    std::string stamp = std::to_string(std::time(nullptr));
    QuizRepository quizRepo;
    QuestionRepository qRepo;
    OptionRepository oRepo;
    auto makeQuiz = [&](const std::string& title, int easy, int normal, int hard) {
        Quiz quiz(0, title + stamp, "sementara");
        quizRepo.save(quiz);
        auto add = [&](int n, const char* level) {
            for (int i = 0; i < n; ++i) {
                Question q(0, quiz.getId(), std::string("sv ") + level + std::to_string(i));
                q.setDifficulty(level);
                qRepo.save(q);
                for (int k = 0; k < 3; ++k) { Option o(0, q.getId(), "p" + std::to_string(k), k == 0); oRepo.save(o); }
            }
        };
        add(easy, "easy"); add(normal, "normal"); add(hard, "hard");
        return quiz.getId();
    };
    int bigQuiz = makeQuiz("TES_SV_", 10, 14, 8);      // 32 soal: 3 ronde baru, ronde 4 putar ulang
    int tinyQuiz = makeQuiz("TES_SV_KECIL_", 0, 4, 0); // 4 soal: kurang dari 10

    int userId = execInsertId("INSERT INTO users (username, password_hash, role) VALUES (?, 'x', 'player')",
                              "tsv" + stamp.substr(stamp.size() > 8 ? stamp.size() - 8 : 0));
    CHECK(userId > 0);

    CharacterRepository charRepo;
    auto chars = charRepo.findAll();
    CHECK(!chars.empty());
    const int charId = chars.empty() ? 1 : chars[0]->getId();
    auto expectedDamage = [&](int round) { return charRepo.findById(charId)->takeDamage(SurvivalRules::damageForRound(round)); };

    SurvivalEngine eng([] { return g_now; }, [&] { return qRepo.findByQuizId(bigQuiz); });
    SurvivalEngine engTiny([] { return g_now; }, [&] { return qRepo.findByQuizId(tinyQuiz); });
    std::mt19937 rng(3);
    const std::string owner = "owner_sv_" + stamp, stranger = "stranger_sv_" + stamp;

    std::cout << "[TEST] 1. Mulai: soal pertama, kunci tidak bocor, soal kurang ditolak..." << std::endl;
    auto st = eng.start(owner, 0, "Tamu", charId, rng);
    CHECK(st.status == 201 && st.body["hp"] == st.body["max_hp"]);
    auto q1 = st.body["question"];
    CHECK(q1["round"] == 1 && q1["position"] == 1 && q1["total"] == 10 && q1["damage_per_wrong"] == 10);
    CHECK(q1["points_per_correct"] == 10 && q1["options"].size() == 3);
    CHECK(st.body.dump().find("is_correct") == std::string::npos);
    CHECK(eng.start(owner, 0, "X", 99999999, rng).status == 400);                 // karakter tidak ada
    auto tiny = engTiny.start(owner, 0, "X", charId, rng);
    CHECK(tiny.status == 400 && tiny.body["error"].get<std::string>().find("10") != std::string::npos);

    std::cout << "[TEST] 2. Salah posisi, salah pilihan, bukan pemilik, status..." << std::endl;
    int runId = st.body["run_id"];
    int qid1 = q1["question_id"];
    CHECK(eng.answer(stranger, runId, 1, 0).status == 404);
    CHECK(eng.answer(owner, runId, 2, 0).status == 409);
    CHECK(eng.answer(owner, runId, 1, 99999999).status == 400);
    CHECK(eng.state(stranger, runId).status == 404);
    CHECK(eng.next(owner, runId, rng).status == 409);                             // belum checkpoint
    CHECK(eng.stop(owner, runId).status == 409);
    auto again = eng.state(owner, runId);
    CHECK(again.body["status"] == "active" && again.body["question"]["question_id"] == qid1);
    CHECK(again.body["question"]["options"] == q1["options"]);                    // urutan stabil saat dimuat ulang
    CHECK(again.body.dump().find("is_correct") == std::string::npos);

    std::cout << "[TEST] 3. Ronde 1 semua benar: poin, komposisi soal, checkpoint..." << std::endl;
    std::map<std::string, int> diff1;
    auto cp1 = playRound(eng, owner, runId, q1, 'c', &diff1);
    CHECK(diff1["easy"] == 6 && diff1["normal"] == 4 && diff1["hard"] == 0);
    CHECK(cp1["status"] == "checkpoint" && cp1["finished"] == false);
    CHECK(cp1["banked_points"] == 100 && cp1["pouch_points"] == 0 && cp1["points_gained"] == 10);
    CHECK(cp1["checkpoint"]["round_cleared"] == 1 && cp1["checkpoint"]["heal"] == 0 && cp1["checkpoint"]["next_round"] == 2);
    CHECK(cp1["checkpoint"]["next_damage_per_wrong"] == 12 && cp1["checkpoint"]["next_points_per_correct"] == 20);
    CHECK(eng.answer(owner, runId, 1, 0).status == 409);                          // harus pilih lanjut/berhenti
    auto stCp = eng.state(owner, runId);
    CHECK(stCp.body["status"] == "checkpoint" && stCp.body["checkpoint"]["banked_points"] == 100);

    std::cout << "[TEST] 4. Ronde 2: damage naik, pemulihan tidak melebihi HP maksimal..." << std::endl;
    auto n2 = eng.next(owner, runId, rng);
    CHECK(n2.status == 200 && n2.body["round"] == 2 && n2.body["recycled"] == false);
    CHECK(n2.body["question"]["position"] == 1 && n2.body["question"]["damage_per_wrong"] == 12);
    auto q2 = n2.body["question"];
    int w1 = q2["question_id"];
    auto wr = eng.answer(owner, runId, 1, wrongOptionOf(w1));
    int dmg2 = expectedDamage(2);
    CHECK(wr.body["is_correct"] == false && wr.body["damage_taken"] == dmg2);
    CHECK(wr.body["hp_after"] == 100 - dmg2 && !wr.body["hit_animation"].get<std::string>().empty());
    CHECK(eng.next(owner, runId, rng).status == 409);                             // masih bermain
    std::map<std::string, int> diff2;
    auto cp2 = playRound(eng, owner, runId, wr.body["next_question"], 'c', &diff2);
    CHECK(cp2["status"] == "checkpoint" && cp2["banked_points"] == 100 + 9 * 20);
    int healExpected = std::min(20, dmg2);
    CHECK(cp2["checkpoint"]["heal"] == healExpected && cp2["checkpoint"]["hp"] == 100);

    std::cout << "[TEST] 5. Tamu berhenti: tidak ada skor atau koin..." << std::endl;
    auto stop = eng.stop(owner, runId);
    CHECK(stop.status == 200 && stop.body["finished"] == true && stop.body["summary"]["score"] == 280);
    CHECK(stop.body["summary"]["coins_earned"] == 0 && stop.body["summary"]["saved"] == false);
    CHECK(stop.body["summary"]["reason"] == "stopped" && stop.body["summary"]["rounds_cleared"] == 2);
    CHECK(eng.answer(owner, runId, 1, 0).status == 409 && eng.next(owner, runId, rng).status == 409);
    CHECK(eng.stop(owner, runId).status == 409);
    CHECK(eng.state(owner, runId).body["summary"]["score"] == 280);

    std::cout << "[TEST] 6. Pemain login berhenti: skor dan koin tersimpan..." << std::endl;
    SurvivalRepository repo;
    auto s2 = eng.start(owner, userId, "Pemain", charId, rng);
    int run2 = s2.body["run_id"];
    auto c2 = playRound(eng, owner, run2, s2.body["question"], 'c');
    CHECK(c2["status"] == "checkpoint" && c2["banked_points"] == 100);
    auto stop2 = eng.stop(owner, run2);
    CHECK(stop2.body["summary"]["coins_earned"] == 100 && stop2.body["summary"]["saved"] == true);
    CHECK(repo.coins(userId) == 100);

    std::cout << "[TEST] 7. Mati di ronde 2: poin kantong hangus, poin aman tetap..." << std::endl;
    auto s3 = eng.start(owner, userId, "Pemain", charId, rng);
    int run3 = s3.body["run_id"];
    auto c3 = playRound(eng, owner, run3, s3.body["question"], 'c');
    auto n3 = eng.next(owner, run3, rng);
    int qa = n3.body["question"]["question_id"];
    auto oneRight = eng.answer(owner, run3, 1, correctOptionOf(qa));
    CHECK(oneRight.body["points_gained"] == 20 && oneRight.body["pouch_points"] == 20 && oneRight.body["banked_points"] == 100);
    auto dead = playToDeath(eng, owner, run3, oneRight.body["next_question"], rng);
    CHECK(dead["finished"] == true && dead["status"] == "over" && dead["hp_after"] == 0);
    CHECK(dead["summary"]["score"] == 100 && dead["summary"]["reason"] == "dead" && dead["summary"]["rounds_cleared"] >= 1);
    CHECK(dead["summary"]["coins_earned"] == 100 && repo.coins(userId) == 200);
    CHECK(!dead.contains("next_question") && !dead.contains("checkpoint"));
    CHECK(eng.stop(owner, run3).status == 409);

    std::cout << "[TEST] 8. Mati di ronde 1 tanpa poin aman: tidak ada skor..." << std::endl;
    auto s4 = eng.start(owner, userId, "Pemain", charId, rng);
    auto dead4 = playToDeath(eng, owner, s4.body["run_id"], s4.body["question"], rng);
    CHECK(dead4["finished"] == true && dead4["summary"]["score"] == 0 && dead4["summary"]["coins_earned"] == 0);
    CHECK(repo.coins(userId) == 200);

    std::cout << "[TEST] 9. Papan skor survival..." << std::endl;
    auto top = repo.topScores(500);
    int mine = 0;
    bool sorted = true;
    for (size_t i = 0; i < top.size(); ++i) {
        if (top[i].playerName == "Pemain") ++mine;
        if (i > 0 && top[i - 1].score < top[i].score) sorted = false;
    }
    CHECK(mine == 2 && sorted);

    std::cout << "[TEST] 10. Waktu habis dihitung salah..." << std::endl;
    auto s5 = eng.start(owner, 0, "Waktu", charId, rng);
    int run5 = s5.body["run_id"], qid5 = s5.body["question"]["question_id"];
    g_now += 90000;
    auto late = eng.answer(owner, run5, 1, correctOptionOf(qid5));
    CHECK(late.body["is_correct"] == false && late.body["timed_out"] == true && late.body["damage_taken"] == expectedDamage(1));
    CHECK(late.body["points_gained"] == 0);
    CHECK(late.body["next_question"]["remaining_ms"] == late.body["next_question"]["time_limit_sec"].get<int>() * 1000);

    std::cout << "[TEST] 11. Soal baru habis: ronde 4 memutar ulang soal..." << std::endl;
    auto s6 = eng.start(owner, 0, "Panjang", charId, rng);
    int run6 = s6.body["run_id"];
    auto cp = playRound(eng, owner, run6, s6.body["question"], 'c');
    std::set<int> seen;
    for (int round = 2; round <= 4; ++round) {
        CHECK(cp["status"] == "checkpoint");
        auto nx = eng.next(owner, run6, rng);
        CHECK(nx.status == 200 && nx.body["round"] == round);
        CHECK(nx.body["recycled"] == (round == 4));
        cp = playRound(eng, owner, run6, nx.body["question"], 'c');
        CHECK(cp["checkpoint"]["round_cleared"] == round);
    }
    CHECK(repo.usedQuestionIds(run6).size() == 32);                               // ronde 1-3 tidak ada soal ganda
    CHECK(repo.questionIds(run6, 4).size() == 10);
    CHECK(cp["banked_points"] == 100 + 200 + 300 + 400);
    auto st6 = eng.state(owner, run6);
    CHECK(st6.body["status"] == "checkpoint" && st6.body["round"] == 4);

    std::cout << "[TEST] 12. Keadaan tahan dimuat ulang (engine baru)..." << std::endl;
    SurvivalEngine eng2([] { return g_now; }, [&] { return qRepo.findByQuizId(bigQuiz); });
    auto reloaded = eng2.next(owner, run6, rng);
    CHECK(reloaded.status == 200 && reloaded.body["round"] == 5);
    auto s5state = eng2.state(owner, run6);
    CHECK(s5state.body["status"] == "active" && s5state.body["question"]["round"] == 5);

    // bersih-bersih
    for (const char* sql : {"DELETE FROM survival_runs WHERE owner_hash = ?"}) {
        for (const auto& o : {owner, stranger}) { auto d = QuizGame::Database::getInstance().prepare(sql); d->bindString(1, o); d->execute(); }
    }
    {
        auto d = QuizGame::Database::getInstance().prepare("DELETE FROM users WHERE id = ?");
        d->bindInt(1, userId); d->execute();                                       // skor dan dompet ikut terhapus
    }
    for (int id : {bigQuiz, tinyQuiz}) quizRepo.remove(id);

    std::cout << std::endl << "Hasil: " << g_passed << " lulus, " << g_failed << " gagal." << std::endl;
    return g_failed == 0 ? 0 : 1;
}
