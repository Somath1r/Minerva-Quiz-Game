#include "Angel.h"

Angel::Angel(int id, const std::string& name,
             const std::string& spriteIdle, const std::string& spriteHit, const std::string& spriteWin, int hp)
    : Character(id, name, "angel", spriteIdle, spriteHit, spriteWin, hp) {}

std::string Angel::getHitAnimation() const {
    return "angel-halo-flicker";
}

std::string Angel::getSpecialTrait() const {
    return "Penyembuh: tiap jawaban benar memulihkan 5 HP (tidak melebihi HP maksimal), dan poin survival 5% lebih banyak.";
}
