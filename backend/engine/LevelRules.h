#pragma once
#ifndef LEVEL_RULES_H
#define LEVEL_RULES_H

#include <string>

// =========================================================================
// LevelRules: level dan rank pemain dari total poin seumur hidup.
//  - Naik dari level n ke level n+1 butuh 100 x n poin.
//    Jadi level L dimulai di 50 x L x (L-1) poin: level 2 di 100, level 3 di 300, level 5 di 1000.
//  - Rank mengikuti level: 1-4 Pemula, 5-9 Cendekia, 10-19 Pustakawan, 20 ke atas Minerva.
//  - Tanpa database, jadi mudah dites.
// =========================================================================

struct LevelInfo {
    int level = 1;
    std::string rank;
    long long totalPoints = 0;
    long long pointsIntoLevel = 0;   // poin yang sudah terkumpul di level ini
    long long pointsForNext = 0;     // poin yang dibutuhkan untuk naik ke level berikutnya
};

class LevelRules {
public:
    static long long startPointsOf(int level);   // poin minimal untuk level tersebut
    static std::string rankOf(int level);
    static LevelInfo forPoints(long long totalPoints);   // poin negatif dianggap 0
};

#endif // LEVEL_RULES_H