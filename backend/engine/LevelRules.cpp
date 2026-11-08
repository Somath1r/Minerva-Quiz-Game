#include "LevelRules.h"

long long LevelRules::startPointsOf(int level) {
    if (level <= 1) return 0;
    return 50LL * level * (level - 1);
}

std::string LevelRules::rankOf(int level) {
    if (level >= 20) return "Minerva";
    if (level >= 10) return "Pustakawan";
    if (level >= 5) return "Cendekia";
    return "Pemula";
}

LevelInfo LevelRules::forPoints(long long totalPoints) {
    if (totalPoints < 0) totalPoints = 0;
    int level = 1;
    while (startPointsOf(level + 1) <= totalPoints) ++level;

    LevelInfo info;
    info.level = level;
    info.rank = rankOf(level);
    info.totalPoints = totalPoints;
    info.pointsIntoLevel = totalPoints - startPointsOf(level);
    info.pointsForNext = startPointsOf(level + 1) - startPointsOf(level);
    return info;
}