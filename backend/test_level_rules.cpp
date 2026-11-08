#include <iostream>
#include "engine/LevelRules.h"

// Tes aturan level. Tanpa database dan tanpa assert, jadi tetap berjalan di build Release.
static int g_failed = 0;
static int g_passed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) { ++g_passed; }                                                \
        else { ++g_failed; std::cerr << "  [GAGAL] " #cond "  (baris " << __LINE__ << ")" << std::endl; } \
    } while (0)

int main() {
    std::cout << "[TEST] Batas level..." << std::endl;
    CHECK(LevelRules::startPointsOf(1) == 0 && LevelRules::startPointsOf(0) == 0);
    CHECK(LevelRules::startPointsOf(2) == 100);
    CHECK(LevelRules::startPointsOf(3) == 300);
    CHECK(LevelRules::startPointsOf(5) == 1000);
    CHECK(LevelRules::startPointsOf(10) == 4500);
    CHECK(LevelRules::startPointsOf(20) == 19000);

    std::cout << "[TEST] Poin menjadi level..." << std::endl;
    CHECK(LevelRules::forPoints(0).level == 1);
    CHECK(LevelRules::forPoints(99).level == 1);
    CHECK(LevelRules::forPoints(100).level == 2);
    CHECK(LevelRules::forPoints(299).level == 2);
    CHECK(LevelRules::forPoints(300).level == 3);
    CHECK(LevelRules::forPoints(999).level == 4);
    CHECK(LevelRules::forPoints(1000).level == 5);
    CHECK(LevelRules::forPoints(-50).level == 1 && LevelRules::forPoints(-50).totalPoints == 0);
    CHECK(LevelRules::forPoints(19000).level == 20);
    CHECK(LevelRules::forPoints(18999).level == 19);

    std::cout << "[TEST] Sisa poin ke level berikutnya..." << std::endl;
    auto a = LevelRules::forPoints(0);
    CHECK(a.pointsIntoLevel == 0 && a.pointsForNext == 100);
    auto b = LevelRules::forPoints(250);          // level 2 mulai 100, level 3 mulai 300
    CHECK(b.level == 2 && b.pointsIntoLevel == 150 && b.pointsForNext == 200 && b.totalPoints == 250);
    auto c = LevelRules::forPoints(300);
    CHECK(c.level == 3 && c.pointsIntoLevel == 0 && c.pointsForNext == 300);
    // pointsIntoLevel selalu di antara 0 dan pointsForNext - 1
    bool inRange = true, monotone = true;
    int prev = 1;
    for (long long p = 0; p <= 25000; p += 7) {
        auto i = LevelRules::forPoints(p);
        if (i.pointsIntoLevel < 0 || i.pointsIntoLevel >= i.pointsForNext) inRange = false;
        if (i.level < prev) monotone = false;
        prev = i.level;
    }
    CHECK(inRange);
    CHECK(monotone);

    std::cout << "[TEST] Rank..." << std::endl;
    CHECK(LevelRules::rankOf(1) == "Pemula" && LevelRules::rankOf(4) == "Pemula");
    CHECK(LevelRules::rankOf(5) == "Cendekia" && LevelRules::rankOf(9) == "Cendekia");
    CHECK(LevelRules::rankOf(10) == "Pustakawan" && LevelRules::rankOf(19) == "Pustakawan");
    CHECK(LevelRules::rankOf(20) == "Minerva" && LevelRules::rankOf(80) == "Minerva");
    CHECK(LevelRules::forPoints(1000).rank == "Cendekia");
    CHECK(LevelRules::forPoints(4499).rank == "Cendekia" && LevelRules::forPoints(4500).rank == "Pustakawan");

    std::cout << std::endl << "Hasil: " << g_passed << " lulus, " << g_failed << " gagal." << std::endl;
    return g_failed == 0 ? 0 : 1;
}