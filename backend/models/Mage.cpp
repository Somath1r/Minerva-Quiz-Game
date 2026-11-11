#include "Mage.h"

Mage::Mage(int id, const std::string& name,
           const std::string& spriteIdle, const std::string& spriteHit, const std::string& spriteWin,
           int hp)
    : Character(id, name, "mage", spriteIdle, spriteHit, spriteWin, hp) {}

std::string Mage::getHitAnimation() const {
    return "mage-barrier-shatter";
}

std::string Mage::getSpecialTrait() const {
    return "Perisai Sihir: tiap ronde punya 1 perisai yang menahan satu serangan dari jawaban salah di mode survival. Perisai pecah saat kena dan pulih di checkpoint.";
}
