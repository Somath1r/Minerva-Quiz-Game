#pragma once
#ifndef DEMON_H
#define DEMON_H

#include "Character.h"

// PEWARISAN & POLIMORFISME: Demon, karakter tangguh (dibeli di toko). HP maksimal 125.
class Demon : public Character {
public:
    static constexpr int kMaxHp = 125;

    Demon(int id, const std::string& name,
          const std::string& spriteIdle, const std::string& spriteHit, const std::string& spriteWin,
          int hp = -1);

    std::string getHitAnimation() const override;
    std::string getSpecialTrait() const override;

    // Skill pasif: HP lebih banyak (lewat HP maksimal) dan poin 5% lebih banyak (survival)
    int pointsPercent() const override { return 105; }
};

#endif // DEMON_H
