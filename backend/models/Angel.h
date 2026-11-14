#pragma once
#ifndef ANGEL_H
#define ANGEL_H

#include "Character.h"

// PEWARISAN & POLIMORFISME: Angel, karakter penyembuh (dibeli di toko).
class Angel : public Character {
public:
    Angel(int id, const std::string& name,
          const std::string& spriteIdle, const std::string& spriteHit, const std::string& spriteWin,
          int hp = -1);

    std::string getHitAnimation() const override;
    std::string getSpecialTrait() const override;

    // Skill pasif: pulih 5 HP tiap jawaban benar, poin 5% lebih banyak (survival)
    int healOnCorrect() const override { return 5; }
    int pointsPercent() const override { return 105; }
};

#endif // ANGEL_H
