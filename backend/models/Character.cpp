#include "Character.h"

Character::Character(int id, const std::string& name, const std::string& type,
                     const std::string& spriteIdle, const std::string& spriteHit, const std::string& spriteWin,
                     int hp, int maxHp)
    : id_(id), name_(name), type_(type),
      spriteIdle_(spriteIdle), spriteHit_(spriteHit), spriteWin_(spriteWin),
      hp_(hp < 0 ? maxHp : std::clamp(hp, 0, maxHp)), maxHp_(maxHp) {}

// ENKAPSULASI: Menjaga HP tidak melebihi HP maksimal karakter
void Character::heal(int amount) {
    if (amount > 0) {
        hp_ = std::min(maxHp_, hp_ + amount);
    }
}

// ENKAPSULASI: HP hanya berkurang lewat method ini dan tidak pernah di bawah 0
int Character::takeDamage(int damage) {
    if (damage <= 0) return 0;
    int lost = std::min(hp_, damage);
    hp_ -= lost;
    return lost;
}

nlohmann::json Character::toJson() const {
    nlohmann::json j;
    j["id"] = id_;
    j["name"] = name_;
    j["type"] = type_;
    j["sprite_idle"] = spriteIdle_;
    j["sprite_hit"] = spriteHit_;
    j["sprite_win"] = spriteWin_;
    j["hp"] = hp_;
    j["max_hp"] = maxHp_;
    j["special_trait"] = getSpecialTrait();
    j["skill"] = {{"damage_percent", damagePercent()}, {"points_percent", pointsPercent()}, {"shield", hasShield()}, {"heal_on_correct", healOnCorrect()}};
    return j;
}
