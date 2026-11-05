#include <iostream>
#include <map>
#include <set>
#include <string>
#include "engine/QuestionSelector.h"

// Tes pemilihan soal. Tidak memakai database dan tidak memakai assert,
// jadi tetap berjalan di build Release.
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
    auto add = [&](int count, const char* level) {
        for (int i = 0; i < count; ++i) {
            Question q(g_nextId++, 1, std::string("soal ") + level + " " + std::to_string(i));
            q.setDifficulty(level);
            for (int k = 0; k < 4; ++k) q.addOption(Option(q.getId() * 10 + k, q.getId(), "p" + std::to_string(k), k == 0));
            pool.push_back(q);
        }
    };
    add(easy, "easy"); add(normal, "normal"); add(hard, "hard");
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

static void testCounts() {
    std::cout << "[TEST] 1. Jumlah soal yang diizinkan..." << std::endl;
    for (int n : {10, 15, 20, 30}) CHECK(QuestionSelector::isAllowedCount(n));
    for (int n : {0, 5, 9, 12, 25, 31, -10}) CHECK(!QuestionSelector::isAllowedCount(n));
    std::mt19937 rng(1);
    auto pool = makePool(20, 20, 20);
    CHECK(!QuestionSelector::select(pool, 12, rng).ok);
}

static void testQuota() {
    std::cout << "[TEST] 2. Pembagian jatah 25/45/30..." << std::endl;
    std::mt19937 rng(7);
    auto pool = makePool(40, 40, 40);
    struct Case { int n, e, nm, h; } cases[] = { {10, 3, 4, 3}, {15, 4, 6, 5}, {20, 5, 9, 6}, {30, 8, 13, 9} };
    for (const auto& c : cases) {
        auto r = QuestionSelector::select(pool, c.n, rng);
        auto m = countByLevel(r.questions);
        CHECK(r.ok && (int)r.questions.size() == c.n);
        CHECK(m["easy"] == c.e && m["normal"] == c.nm && m["hard"] == c.h);
        CHECK(noDuplicates(r.questions));
        CHECK(sortedByLevel(r.questions));
    }
}

static void testShortfall() {
    std::cout << "[TEST] 3. Soal kurang diganti dari tingkat terdekat..." << std::endl;
    std::mt19937 rng(3);
    // sulit cuma 1: 2 kekurangan diambil dari sedang
    auto r = QuestionSelector::select(makePool(30, 30, 1), 10, rng);
    auto m = countByLevel(r.questions);
    CHECK(r.ok && r.questions.size() == 10 && m["hard"] == 1 && m["easy"] == 3 && m["normal"] == 6);
    CHECK(noDuplicates(r.questions) && sortedByLevel(r.questions));

    // hampir semuanya mudah: total tetap 10, tanpa duplikat
    r = QuestionSelector::select(makePool(20, 1, 0), 10, rng);
    CHECK(r.ok && r.questions.size() == 10 && noDuplicates(r.questions) && sortedByLevel(r.questions));

    // semua soal sulit
    r = QuestionSelector::select(makePool(0, 0, 12), 10, rng);
    CHECK(r.ok && r.questions.size() == 10 && countByLevel(r.questions)["hard"] == 10);

    // tepat sebanyak yang diminta
    r = QuestionSelector::select(makePool(0, 10, 0), 10, rng);
    CHECK(r.ok && r.questions.size() == 10 && noDuplicates(r.questions));
}

static void testTooFew() {
    std::cout << "[TEST] 4. Soal kurang dari jumlah diminta ditolak..." << std::endl;
    std::mt19937 rng(5);
    auto r = QuestionSelector::select(makePool(3, 3, 3), 10, rng);
    CHECK(!r.ok && r.questions.empty() && !r.error.empty());
    r = QuestionSelector::select({}, 10, rng);
    CHECK(!r.ok);
}

static void testOptions() {
    std::cout << "[TEST] 5. Pilihan diacak tapi tidak berubah isinya..." << std::endl;
    auto pool = makePool(10, 10, 10);
    int firstCorrectAt[4] = {0, 0, 0, 0};
    bool intact = true;
    for (int seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        auto r = QuestionSelector::select(pool, 10, rng);
        for (const auto& q : r.questions) {
            const auto& o = q.getOptions();
            int correct = 0, pos = -1;
            std::set<int> ids;
            for (size_t i = 0; i < o.size(); ++i) {
                if (o[i].getIsCorrect()) { ++correct; pos = (int)i; }
                ids.insert(o[i].getId());
            }
            if (o.size() != 4 || correct != 1 || ids.size() != 4) intact = false;
            if (pos >= 0) firstCorrectAt[pos]++;
        }
    }
    CHECK(intact);
    for (int p = 0; p < 4; ++p) CHECK(firstCorrectAt[p] > 100);   // kunci muncul di semua posisi
}

static void testRandomness() {
    std::cout << "[TEST] 6. Acak, tapi bisa diulang dengan seed sama..." << std::endl;
    auto pool = makePool(30, 30, 30);
    std::mt19937 a(42), b(42), c(43);
    auto ra = QuestionSelector::select(pool, 20, a);
    auto rb = QuestionSelector::select(pool, 20, b);
    auto rc = QuestionSelector::select(pool, 20, c);
    bool same = true, diff = false;
    for (size_t i = 0; i < ra.questions.size(); ++i) {
        if (ra.questions[i].getId() != rb.questions[i].getId()) same = false;
        if (ra.questions[i].getId() != rc.questions[i].getId()) diff = true;
    }
    CHECK(same);
    CHECK(diff);

    // semua soal pernah terpilih seiring banyak permainan
    std::set<int> seen;
    std::mt19937 rng(9);
    for (int i = 0; i < 300; ++i)
        for (const auto& q : QuestionSelector::select(pool, 10, rng).questions) seen.insert(q.getId());
    CHECK(seen.size() == pool.size());
}

static void testNoMutation() {
    std::cout << "[TEST] 7. Daftar soal asli tidak berubah..." << std::endl;
    auto pool = makePool(10, 10, 10);
    auto before = pool.front().getOptions();
    std::mt19937 rng(11);
    QuestionSelector::select(pool, 10, rng);
    const auto& after = pool.front().getOptions();
    bool same = before.size() == after.size();
    for (size_t i = 0; same && i < before.size(); ++i) same = before[i].getId() == after[i].getId();
    CHECK(same && pool.size() == 30);
}

int main() {
    std::cout << "=== TES PEMILIHAN SOAL ===" << std::endl;
    testCounts();
    testQuota();
    testShortfall();
    testTooFew();
    testOptions();
    testRandomness();
    testNoMutation();
    std::cout << "\nHasil: " << g_passed << " lulus, " << g_failed << " gagal." << std::endl;
    return g_failed == 0 ? 0 : 1;
}