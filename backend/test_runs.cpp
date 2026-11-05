#include <ctime>
#include <iostream>
#include <set>
#include <string>
#include "config.h"
#include "db.h"
#include "engine/RunEngine.h"
#include "repositories/AuthSchema.h"
#include "repositories/OptionRepository.h"

// Tes mesin permainan (memakai MySQL, dilewati otomatis bila tidak aktif).
// Memakai kuis sementara dan jam palsu; kuis dihapus di akhir (run dan skor ikut terhapus).
// Memakai CHECK sendiri (bukan assert) supaya tetap berjalan di build Release.
static int g_failed = 0;
static int g_passed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) { ++g_passed; }                                                \
        else { ++g_failed; std::cerr << "  [GAGAL] " #cond "  (baris " << __LINE__ << ")" << std::endl; } \
    } while (0)

static long long g_now = 1000000;   // jam palsu (ms)

// Kunci jawaban benar dicari lewat repository (bukan dari balasan server).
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

// Memainkan satu permainan sampai selesai. mode: 'c' semua benar, 'w' semua salah.
static nlohmann::json playAll(RunEngine& eng, const std::string& owner, nlohmann::json startBody, char mode) {
    int runId = startBody["run_id"];
    nlohmann::json q = startBody["question"];
    nlohmann::json last;
    for (int guard = 0; guard < 40; ++guard) {
        int qid = q["question_id"];
        int opt = mode == 'c' ? correctOptionOf(qid) : wrongOptionOf(qid);
        auto r = eng.answer(owner, runId, q["position"], opt);
        last = r.body;
        if (r.status != 200 || last["finished"].get<bool>()) return last;
        q = last["next_question"];
    }
    return last;
}

int main() {
    auto& cfg = QuizGame::ConfigManager::getInstance();
    cfg.loadFromFile("config.json");
    QuizGame::Database::getInstance().initialize(cfg.getDbConfig());
    if (QuizGame::Database::getInstance().isUsingFallback() || !AuthSchema::ensure()) {
        std::cout << "[SKIP] Tes mesin permainan dilewati (MySQL tidak aktif)." << std::endl;
        return 0;
    }
    std::cout << "=== TES MESIN PERMAINAN ===" << std::endl;

    // kuis sementara: 4 mudah, 8 sedang, 4 sulit = 16 soal, tiap soal 3 pilihan (pilihan ke-0 benar)
    QuizRepository quizRepo;
    Quiz quiz(0, "TES_RUN_" + std::to_string(std::time(nullptr)), "sementara");
    quizRepo.save(quiz);
    QuestionRepository qRepo;
    OptionRepository oRepo;
    auto addQuestions = [&](int quizId, int n, const char* level) {
        for (int i = 0; i < n; ++i) {
            Question q(0, quizId, std::string("tes ") + level + std::to_string(i));
            q.setDifficulty(level);
            qRepo.save(q);
            for (int k = 0; k < 3; ++k) { Option o(0, q.getId(), "p" + std::to_string(k), k == 0); oRepo.save(o); }
        }
    };
    addQuestions(quiz.getId(), 4, "easy");
    addQuestions(quiz.getId(), 8, "normal");
    addQuestions(quiz.getId(), 4, "hard");
    Quiz tiny(0, "TES_RUN_KECIL_" + std::to_string(std::time(nullptr)), "sementara");
    quizRepo.save(tiny);
    addQuestions(tiny.getId(), 3, "normal");

    CharacterRepository charRepo;
    auto chars = charRepo.findAll();
    CHECK(!chars.empty());
    const int charId = chars.empty() ? 1 : chars[0]->getId();

    RunEngine eng([] { return g_now; });
    std::mt19937 rng(1);
    const std::string owner = "owner-A", stranger = "owner-B";

    std::cout << "[TEST] 1. Mulai permainan: validasi..." << std::endl;
    CHECK(eng.start(owner, 0, "Tes", quiz.getId(), charId, 12, rng).status == 400);        // jumlah tidak diizinkan
    CHECK(eng.start(owner, 0, "Tes", 99999999, charId, 10, rng).status == 404);            // kuis tidak ada
    CHECK(eng.start(owner, 0, "Tes", quiz.getId(), 99999999, 10, rng).status == 400);      // karakter tidak ada
    CHECK(eng.start(owner, 0, "Tes", tiny.getId(), charId, 10, rng).status == 400);        // soal kurang

    std::cout << "[TEST] 2. Mulai permainan: isi balasan..." << std::endl;
    auto st = eng.start(owner, 0, "Tes", quiz.getId(), charId, 10, rng);
    CHECK(st.status == 201);
    CHECK(st.body["total"] == 10 && st.body["hp"] == 100 && st.body["damage_per_wrong"] == 10);
    auto q1 = st.body["question"];
    CHECK(q1["position"] == 1 && q1["options"].size() == 3 && q1["time_limit_sec"] == 20);   // soal pertama = mudah
    CHECK(st.body.dump().find("is_correct") == std::string::npos);                          // kunci tidak bocor

    std::cout << "[TEST] 3. Lanjut ulang (state) memberi soal dan urutan pilihan yang sama..." << std::endl;
    g_now += 5000;
    auto again = eng.state(owner, st.body["run_id"]);
    CHECK(again.status == 200 && again.body["status"] == "active");
    CHECK(again.body["question"]["question_id"] == q1["question_id"]);
    CHECK(again.body["question"]["options"] == q1["options"]);
    CHECK(again.body["question"]["remaining_ms"] == 15000);
    CHECK(again.body.dump().find("is_correct") == std::string::npos);
    CHECK(eng.state(stranger, st.body["run_id"]).status == 404);                            // bukan pemiliknya

    std::cout << "[TEST] 4. Salah satu kali: damage, animasi, soal berikutnya..." << std::endl;
    int runId = st.body["run_id"];
    int qid1 = q1["question_id"];
    CHECK(eng.answer(stranger, runId, 1, wrongOptionOf(qid1)).status == 404);               // orang lain tidak bisa menjawab
    CHECK(eng.answer(owner, runId, 2, wrongOptionOf(qid1)).status == 409);                  // posisi tidak cocok
    CHECK(eng.answer(owner, runId, 1, 99999999).status == 400);                             // pilihan bukan milik soal
    auto a1 = eng.answer(owner, runId, 1, wrongOptionOf(qid1));
    CHECK(a1.status == 200 && a1.body["is_correct"] == false && a1.body["timed_out"] == false);
    CHECK(a1.body["damage_taken"] == 10 && a1.body["hp_after"] == 90 && a1.body["finished"] == false);
    CHECK(a1.body["correct_option_id"] == correctOptionOf(qid1));                           // kunci dibuka setelah menjawab
    CHECK(!a1.body["hit_animation"].get<std::string>().empty() && a1.body["hit_animation"] != "none");
    CHECK(a1.body["next_question"]["position"] == 2);
    CHECK(a1.body["next_question"]["remaining_ms"] == a1.body["next_question"]["time_limit_sec"].get<int>() * 1000);
    CHECK(eng.answer(owner, runId, 1, correctOptionOf(qid1)).status == 409);                // jawab ulang soal yang sama ditolak

    std::cout << "[TEST] 5. Waktu habis dihitung salah walau jawabannya benar..." << std::endl;
    int qid2 = a1.body["next_question"]["question_id"];
    g_now += 20000 + RunEngine::kGraceMs - 1;                  // masih dalam toleransi (easy 20 detik)
    // soal 2 bertingkat mudah (batas 20 detik), jadi di sini masih sah
    auto a2 = eng.answer(owner, runId, 2, correctOptionOf(qid2));
    CHECK(a2.body["is_correct"] == true && a2.body["timed_out"] == false);
    int qid3 = a2.body["next_question"]["question_id"];
    g_now += 90000;                                            // jauh melewati batas
    auto a3 = eng.answer(owner, runId, 3, correctOptionOf(qid3));
    CHECK(a3.body["is_correct"] == false && a3.body["timed_out"] == true && a3.body["damage_taken"] == 10);
    CHECK(a3.body["hp_after"] == 80);

    std::cout << "[TEST] 6. Semua benar: menang, skor 100, skor tersimpan..." << std::endl;
    g_now += 1000;
    auto w = eng.start(owner, 0, "Juara", quiz.getId(), charId, 10, rng);
    auto fin = playAll(eng, owner, w.body, 'c');
    CHECK(fin["finished"] == true && fin["status"] == "won" && fin["score"] == 100 && fin["final_hp"] == 100);
    CHECK(fin.contains("session_id") && fin["session_id"].get<int>() > 0);
    CHECK(eng.state(owner, w.body["run_id"]).body["status"] == "won");
    CHECK(eng.answer(owner, w.body["run_id"], 10, 0).status == 409);                        // sudah selesai
    SessionRepository sessRepo;
    auto saved = sessRepo.findById(fin["session_id"]);
    CHECK(saved.has_value() && saved->getScore() == 100 && saved->getPlayerName() == "Juara");

    std::cout << "[TEST] 7. Semua salah: HP habis di soal terakhir, kalah..." << std::endl;
    auto l = eng.start(owner, 0, "Kalah", quiz.getId(), charId, 10, rng);
    auto lose = playAll(eng, owner, l.body, 'w');
    CHECK(lose["finished"] == true && lose["status"] == "lost" && lose["final_hp"] == 0 && lose["score"] == 0);
    CHECK(!lose.contains("next_question"));

    std::cout << "[TEST] 8. 15 soal: damage dibulatkan ke atas (7)..." << std::endl;
    auto s15 = eng.start(owner, 0, "Tes", quiz.getId(), charId, 15, rng);
    CHECK(s15.status == 201 && s15.body["damage_per_wrong"] == 7);
    auto lose15 = playAll(eng, owner, s15.body, 'w');
    CHECK(lose15["status"] == "lost" && lose15["final_hp"] == 0);

    std::cout << "[TEST] 9. Soal diurut mudah -> sedang -> sulit..." << std::endl;
    auto s16 = eng.start(owner, 0, "Tes", quiz.getId(), charId, 15, rng);
    std::string prev = "easy";
    int order[3] = {0, 0, 0};
    auto rank = [](const std::string& d) { return d == "easy" ? 0 : (d == "normal" ? 1 : 2); };
    bool sorted = true;
    nlohmann::json cur = s16.body["question"];
    int rid = s16.body["run_id"];
    for (int i = 0; i < 15; ++i) {
        std::string d = cur["difficulty"];
        if (rank(d) < rank(prev)) sorted = false;
        prev = d;
        order[rank(d)]++;
        auto r = eng.answer(owner, rid, cur["position"], correctOptionOf(cur["question_id"]));
        if (r.body["finished"] == true) break;
        cur = r.body["next_question"];
    }
    CHECK(sorted);
    CHECK(order[0] == 4 && order[1] == 7 && order[2] == 4);   // sulit cuma 4 soal, kekurangan 1 diganti sedang

    // bersihkan: hapus kuis sementara (run, run_questions, skor ikut terhapus lewat cascade)
    quizRepo.remove(quiz.getId());
    quizRepo.remove(tiny.getId());
    std::cout << "\nHasil: " << g_passed << " lulus, " << g_failed << " gagal." << std::endl;
    return g_failed == 0 ? 0 : 1;
}