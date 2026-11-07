#include "UserRepository.h"
#include "../db.h"

namespace {
const char* kColumns = "id, username, password_hash, role, created_at";

UserAccount toAccount(const std::map<std::string, std::string>& r) {
    Role role = roleFromString(r.at("role")).value_or(Role::Player);
    return UserAccount(std::stoi(r.at("id")), r.at("username"), r.at("password_hash"), role,
                       r.count("created_at") ? r.at("created_at") : "");
}
}

std::vector<UserAccount> UserRepository::findAll() {
    std::vector<UserAccount> list;
    auto stmt = QuizGame::Database::getInstance().prepare(
        std::string("SELECT ") + kColumns + " FROM users ORDER BY id ASC");
    for (const auto& r : stmt->executeQuery()) list.push_back(toAccount(r));
    return list;
}

std::optional<UserAccount> UserRepository::findById(int id) {
    auto stmt = QuizGame::Database::getInstance().prepare(
        std::string("SELECT ") + kColumns + " FROM users WHERE id = ?");
    stmt->bindInt(1, id);
    auto rows = stmt->executeQuery();
    if (rows.empty()) return std::nullopt;
    return toAccount(rows[0]);
}

std::optional<UserAccount> UserRepository::findByUsername(const std::string& username) {
    auto stmt = QuizGame::Database::getInstance().prepare(
        std::string("SELECT ") + kColumns + " FROM users WHERE username = ?");
    stmt->bindString(1, username);
    auto rows = stmt->executeQuery();
    if (rows.empty()) return std::nullopt;
    return toAccount(rows[0]);
}

bool UserRepository::save(UserAccount& account) {
    auto stmt = QuizGame::Database::getInstance().prepare(
        "INSERT INTO users (username, password_hash, role) VALUES (?, ?, ?)");
    stmt->bindString(1, account.getUsername());
    stmt->bindString(2, account.getPasswordHash());
    stmt->bindString(3, roleToString(account.getRole()));
    if (!stmt->execute()) return false;
    account.setId(stmt->getLastInsertId());
    return true;
}

bool UserRepository::remove(int id) {
    auto stmt = QuizGame::Database::getInstance().prepare("DELETE FROM users WHERE id = ?");
    stmt->bindInt(1, id);
    return stmt->execute();
}

bool UserRepository::removeWithData(int id) {
    static const char* const kDependent[] = {
        "DELETE FROM auth_sessions WHERE user_id = ?",
        "DELETE FROM game_sessions WHERE user_id = ?",
        "DELETE FROM game_runs WHERE user_id = ?",
        "DELETE FROM survival_runs WHERE user_id = ?",
    };
    auto& db = QuizGame::Database::getInstance();
    for (const char* sql : kDependent) {
        auto stmt = db.prepare(sql);
        stmt->bindInt(1, id);
        if (!stmt->execute()) return false;
    }
    return remove(id);
}

int UserRepository::countAdmins() {
    auto stmt = QuizGame::Database::getInstance().prepare(
        "SELECT COUNT(*) AS c FROM users WHERE role = 'admin'");
    auto rows = stmt->executeQuery();
    if (rows.empty()) return 0;
    return std::stoi(rows[0].at("c"));
}

bool UserRepository::updateRole(int id, Role role) {
    auto stmt = QuizGame::Database::getInstance().prepare("UPDATE users SET role = ? WHERE id = ?");
    stmt->bindString(1, roleToString(role));
    stmt->bindInt(2, id);
    return stmt->execute();
}

bool UserRepository::logRoleChange(int actorId, int targetId, Role oldRole, Role newRole) {
    auto stmt = QuizGame::Database::getInstance().prepare(
        "INSERT INTO role_audit (actor_id, target_id, old_role, new_role) VALUES (?, ?, ?, ?)");
    stmt->bindInt(1, actorId);
    stmt->bindInt(2, targetId);
    stmt->bindString(3, roleToString(oldRole));
    stmt->bindString(4, roleToString(newRole));
    return stmt->execute();
}