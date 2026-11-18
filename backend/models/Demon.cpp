#include "Demon.h"

Demon::Demon(int id, const std::string& name,
             const std::string& spriteIdle, const std::string& spriteHit, const std::string& spriteWin, int hp)
    : Character(id, name, "demon", spriteIdle, spriteHit, spriteWin, hp, kMaxHp) {}

std::string Demon::getHitAnimation() const {
    return "demon-ember-recoil";
}

std::string Demon::getSpecialTrait() const {
    return "Tangguh: di mode survival HP maksimal 125 (karakter lain 100) dan poin 5% lebih banyak.";
}
