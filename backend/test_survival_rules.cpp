#include <iostream>
#include <map>
#include <set>
#include <string>
#include "engine/SurvivalRules.h"
#include "engine/ShopCatalog.h"
#include "models/CharacterFactory.h"

// Tes aturan survival. Tanpa database dan tanpa assert, jadi tetap berjalan di build Release.
static int g_failed = 0;
static int g_passed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) { ++g_passed; }                                                \
        else { ++g_failed; std::cerr << "  [GAGAL] " #cond "  (baris " << __LINE__ << ")" << std::endl; } \
    } while (0)

static int g_nextId = 1;

static std::vector<Question> makePool(int easy, int normal, int hard) {
    std::vector<Question> pool;
    auto add = [&](int count, const char* level, int quizId) {
        for (int i = 0; i < count; ++i) {
            Question q(g_nextId++, quizId, std::string("soal ") + level + " " + std::to_string(i));
            q.setDifficulty(level);
            for (int k = 0; k < 4; ++k) q.addOption(Option(q.getId() * 10 + k, q.getId(), "p" + std::to_string(k), k == 0));
            pool.push_back(q);
        }
    };
    add(easy, "easy", 1); add(normal, "normal", 2); add(hard, "hard", 3);   // tiga kuis berbeda
    return pool;
}

static std::map<std::string, int> countByLevel(const std::vector<Question>& qs) {
    std::map<std::string, int> m;
    for (const auto& q : qs) m[q.getDifficulty()]++;
    return m;
}

static bool noDuplicates(const std::vector<Question>& qs) {
    std::set<int> ids;
    for (const auto& q : qs) ids.insert(q.getId());
    return ids.size() == qs.size();
}

static bool sortedByLevel(const std::vector<Question>& qs) {
    auto rank = [](const std::string& d) { return d == "easy" ? 0 : (d == "normal" ? 1 : 2); };
    for (size_t i = 1; i < qs.size(); ++i)
        if (rank(qs[i - 1].getDifficulty()) > rank(qs[i].getDifficulty())) return false;
    return true;
}

static void testQuota() {
    std::cout << "[TEST] 1. Jatah tingkat per ronde..." << std::endl;
    auto q1 = SurvivalRules::quota(1), q2 = SurvivalRules::quota(2), q3 = SurvivalRules::quota(3);
    auto q4 = SurvivalRules::quota(4), q9 = SurvivalRules::quota(9);
    CHECK(q1.easy == 6 && q1.normal == 4 && q1.hard == 0);
    CHECK(q2.easy == 4 && q2.normal == 4 && q2.hard == 2);
    CHECK(q3.easy == 2 && q3.normal == 4 && q3.hard == 4);
    CHECK(q4.easy == 0 && q4.normal == 5 && q4.hard == 5);
    CHECK(q9.easy == 0 && q9.normal == 5 && q9.hard == 5);
    for (int r : {-5, 0, 1, 2, 3, 4, 5, 10, 100, 1000, 100000}) {
        auto q = SurvivalRules::quota(r);
        CHECK(q.easy + q.normal + q.hard == SurvivalRules::kRoundSize);
        CHECK(q.easy >= 0 && q.normal >= 0 && q.hard >= 0);
    }
    auto q0 = SurvivalRules::quota(0), qn = SurvivalRules::quota(-3);
    CHECK(q0.easy == q1.easy && qn.hard == q1.hard);   // ronde tidak valid dianggap ronde 1
    int prevHard = -1;
    for (int r = 1; r <= 8; ++r) { int h = SurvivalRules::quota(r).hard; CHECK(h >= prevHard); prevHard = h; }
}

static void testDamagePointsHeal() {
    std::cout << "[TEST] 2. Damage, poin, dan pemulihan..." << std::endl;
    int expected[] = {10, 12, 14, 16, 18, 20, 20, 20};
    for (int r = 1; r <= 8; ++r) CHECK(SurvivalRules::damageForRound(r) == expected[r - 1]);
    CHECK(SurvivalRules::damageForRound(0) == 10);
    CHECK(SurvivalRules::damageForRound(100000) == 20);
    CHECK(SurvivalRules::pointsPerCorrect(1) == 10);
    CHECK(SurvivalRules::pointsPerCorrect(2) == 20);
    CHECK(SurvivalRules::pointsPerCorrect(7) == 70);
    CHECK(SurvivalRules::pointsPerCorrect(0) == 10);
    CHECK(SurvivalRules::healAmount(40, 100) == 20);
    CHECK(SurvivalRules::healAmount(90, 100) == 10);   // tidak melebihi HP maksimal
    CHECK(SurvivalRules::healAmount(100, 100) == 0);
    CHECK(SurvivalRules::healAmount(5, 100) == 20);
    CHECK(SurvivalRules::healAmount(120, 100) == 0);   // HP di atas maksimal tidak menghasilkan angka negatif
    CHECK(SurvivalRules::healAmount(0, 15) == 15);
}

static void testSelectRound() {
    std::cout << "[TEST] 3. Pemilihan soal satu ronde..." << std::endl;
    std::mt19937 rng(7);
    auto pool = makePool(30, 30, 30);
    for (int round = 1; round <= 5; ++round) {
        auto s = SurvivalRules::selectRound(pool, {}, round, rng);
        CHECK(s.result.ok && !s.recycled);
        CHECK(static_cast<int>(s.result.questions.size()) == SurvivalRules::kRoundSize);
        CHECK(noDuplicates(s.result.questions));
        CHECK(sortedByLevel(s.result.questions));
        auto c = countByLevel(s.result.questions); auto q = SurvivalRules::quota(round);
        CHECK(c["easy"] == q.easy && c["normal"] == q.normal && c["hard"] == q.hard);
    }
    // soal dari beberapa kuis tercampur
    std::set<int> quizzes;
    for (int i = 0; i < 20; ++i) for (const auto& q : SurvivalRules::selectRound(pool, {}, 2, rng).result.questions) quizzes.insert(q.getQuizId());
    CHECK(quizzes.size() >= 2);
    // pilihan jawaban ikut diacak: urutan pilihan tidak selalu sama dengan aslinya
    bool shuffled = false;
    for (int i = 0; i < 10 && !shuffled; ++i)
        for (const auto& q : SurvivalRules::selectRound(pool, {}, 1, rng).result.questions)
            if (q.getOptions().front().getId() != q.getId() * 10) shuffled = true;
    CHECK(shuffled);
}

static void testUsedAndRecycle() {
    std::cout << "[TEST] 4. Soal yang sudah keluar dan putar ulang..." << std::endl;
    std::mt19937 rng(11);
    auto pool = makePool(15, 15, 15);
    // jalankan 4 ronde berturut-turut: 40 soal keluar dari 45, semuanya belum pernah dipakai
    std::set<int> used;
    for (int round = 1; round <= 4; ++round) {
        auto s = SurvivalRules::selectRound(pool, used, round, rng);
        CHECK(s.result.ok && !s.recycled);
        for (const auto& q : s.result.questions) { CHECK(!used.count(q.getId())); used.insert(q.getId()); }
    }
    CHECK(used.size() == 40);
    // sisa 5 soal baru (< 10): putar ulang, tetap 10 soal berbeda dan ditandai recycled
    auto s5 = SurvivalRules::selectRound(pool, used, 5, rng);
    CHECK(s5.result.ok && s5.recycled);
    CHECK(static_cast<int>(s5.result.questions.size()) == 10 && noDuplicates(s5.result.questions));
    // tepat 10 soal baru tersisa: masih dianggap soal baru
    std::set<int> used35;
    int n = 0;
    for (const auto& q : pool) if (n++ < 35) used35.insert(q.getId());
    auto s10 = SurvivalRules::selectRound(pool, used35, 5, rng);
    CHECK(s10.result.ok && !s10.recycled);
    for (const auto& q : s10.result.questions) CHECK(!used35.count(q.getId()));
    // used berisi id yang tidak ada di pool: diabaikan
    auto sx = SurvivalRules::selectRound(pool, {99999, 88888}, 1, rng);
    CHECK(sx.result.ok && !sx.recycled);
}

static void testShortages() {
    std::cout << "[TEST] 5. Pool kecil atau tidak seimbang..." << std::endl;
    std::mt19937 rng(13);
    auto tiny = makePool(3, 3, 3);   // 9 soal
    auto e = SurvivalRules::selectRound(tiny, {}, 1, rng);
    CHECK(!e.result.ok && !e.result.error.empty() && e.result.questions.empty());
    CHECK(e.result.error.find("10") != std::string::npos && e.result.error.find("9") != std::string::npos);
    CHECK(!SurvivalRules::selectRound({}, {}, 1, rng).result.ok);
    auto exact = makePool(4, 3, 3);   // tepat 10 soal
    auto s = SurvivalRules::selectRound(exact, {}, 3, rng);
    CHECK(s.result.ok && static_cast<int>(s.result.questions.size()) == 10 && noDuplicates(s.result.questions));
    // hanya soal sedang: ronde 1 yang meminta 6 mudah tetap dapat 10 soal
    auto onlyNormal = makePool(0, 25, 0);
    for (int round : {1, 2, 4}) {
        auto r = SurvivalRules::selectRound(onlyNormal, {}, round, rng);
        CHECK(r.result.ok && static_cast<int>(r.result.questions.size()) == 10 && noDuplicates(r.result.questions));
    }
    // soal mudah tidak ada: kekurangan diganti tingkat terdekat (sedang dulu)
    auto noEasy = makePool(0, 20, 20);
    auto r1 = SurvivalRules::selectRound(noEasy, {}, 1, rng);
    CHECK(r1.result.ok && static_cast<int>(r1.result.questions.size()) == 10);
    auto c = countByLevel(r1.result.questions);
    CHECK(c["easy"] == 0 && c["normal"] == 10);
    // soal sulit tidak ada di ronde sulit
    auto noHard = makePool(20, 20, 0);
    auto r4 = SurvivalRules::selectRound(noHard, {}, 4, rng);
    CHECK(r4.result.ok && static_cast<int>(r4.result.questions.size()) == 10 && countByLevel(r4.result.questions)["hard"] == 0);
}

static void testDeterminism() {
    std::cout << "[TEST] 6. Hasil sama untuk seed sama, beda untuk seed beda..." << std::endl;
    auto pool = makePool(20, 20, 20);
    std::mt19937 a(5), b(5), c(6);
    auto sa = SurvivalRules::selectRound(pool, {}, 2, a).result.questions;
    auto sb = SurvivalRules::selectRound(pool, {}, 2, b).result.questions;
    auto sc = SurvivalRules::selectRound(pool, {}, 2, c).result.questions;
    bool same = sa.size() == sb.size(), diff = false;
    for (size_t i = 0; i < sa.size() && same; ++i) same = (sa[i].getId() == sb[i].getId());
    for (size_t i = 0; i < sa.size() && i < sc.size(); ++i) if (sa[i].getId() != sc[i].getId()) diff = true;
    CHECK(same);
    CHECK(diff);
    // pool asli tidak diubah
    CHECK(pool.size() == 60);
}

// Karakter toko: Angel (heal tiap benar), Demon (HP maksimal 125), katalog toko
static void testShopCharacters() {
    std::cout << "[TEST] Angel, Demon, katalog toko..." << std::endl;
    auto angel = CharacterFactory::create("angel", 4, "A", "i", "h", "w");
    auto demon = CharacterFactory::create("demon", 5, "D", "i", "h", "w");
    auto knight = CharacterFactory::create("knight", 1, "K", "i", "h", "w");
    CHECK(angel->getType() == "angel" && angel->healOnCorrect() == 5 && angel->pointsPercent() == 105 && angel->maxHp() == 100 && angel->getHp() == 100);
    CHECK(demon->getType() == "demon" && demon->maxHp() == 125 && demon->getHp() == 125 && demon->pointsPercent() == 105 && demon->healOnCorrect() == 0);
    CHECK(knight->maxHp() == 100 && knight->getHp() == 100 && knight->healOnCorrect() == 0);
    demon->takeDamage(30); CHECK(demon->getHp() == 95);
    demon->heal(100);      CHECK(demon->getHp() == 125);   // heal berhenti di HP maksimal Demon
    angel->takeDamage(98); angel->heal(200); CHECK(angel->getHp() == 100);
    CHECK(SurvivalRules::scaled(10, 105) == 11 && SurvivalRules::scaled(20, 105) == 21);
    CHECK(angel->toJson()["skill"]["heal_on_correct"] == 5 && demon->toJson()["max_hp"] == 125);
    CHECK(ShopCatalog::findCharacter("angel") && ShopCatalog::findCharacter("demon") && !ShopCatalog::findCharacter("knight") && !ShopCatalog::findCharacter("kayu"));
    CHECK(std::string(ShopCatalog::defaultFor("frame")) == "polos" && std::string(ShopCatalog::defaultFor("background")) == "malam");
    CHECK(ShopCatalog::find("padang") && ShopCatalog::find("padang")->kind == "background" && ShopCatalog::find("kayu")->kind == "frame");
}

int main() {
    testShopCharacters();
    testQuota();
    testDamagePointsHeal();
    testSelectRound();
    testUsedAndRecycle();
    testShortages();
    testDeterminism();
    std::cout << std::endl << "Hasil: " << g_passed << " lulus, " << g_failed << " gagal." << std::endl;
    return g_failed == 0 ? 0 : 1;
}
