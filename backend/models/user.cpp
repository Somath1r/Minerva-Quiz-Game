#include "User.h"

std::string roleToString(Role role) {
    switch (role) {
        case Role::Admin:  return "admin";
        case Role::Player: return "player";
        case Role::Guest:  return "guest";
    }
    return "guest";
}

std::optional<Role> roleFromString(const std::string& text) {
    if (text == "admin")  return Role::Admin;
    if (text == "player") return Role::Player;
    if (text == "guest")  return Role::Guest;
    return std::nullopt;
}

nlohmann::json User::toJson() const {
    nlohmann::json j;
    j["id"] = id_;
    j["username"] = name_;
    j["role"] = roleToString(role());   // polimorfik
    j["is_guest"] = isGuest();
    j["permissions"] = {
        {"manage_quizzes", canManageQuizzes()},
        {"play_survival", canPlaySurvival()},
        {"leaderboard", canSubmitToLeaderboard()}
    };
    return j;
}

std::unique_ptr<User> UserFactory::create(Role role, int id, const std::string& name) {
    switch (role) {
        case Role::Admin:  return std::make_unique<Admin>(id, name);
        case Role::Player: return std::make_unique<Player>(id, name);
        case Role::Guest:  break;
    }
    return std::make_unique<Guest>(name);
}

nlohmann::json UserAccount::toJson() const {
    nlohmann::json j;
    j["id"] = id_;
    j["username"] = username_;
    j["role"] = roleToString(role_);
    j["created_at"] = createdAt_;
    return j;
}