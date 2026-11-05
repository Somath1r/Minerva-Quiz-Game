#include "AuthSessionRepository.h"
#include "../db.h"

bool AuthSessionRepository::create(const std::string& tokenHash, int userId,
                                   const std::string& guestName, int ttlSeconds) {
    auto stmt = QuizGame::Database::getInstance().prepare(
        "INSERT INTO auth_sessions (token_hash, user_id, guest_name, expires_at) "
        "VALUES (?, ?, ?, DATE_ADD(NOW(), INTERVAL ? SECOND))");
    stmt->bindString(1, tokenHash);
    if (userId > 0) { stmt->bindInt(2, userId); stmt->bindNull(3); }
    else            { stmt->bindNull(2); stmt->bindString(3, guestName); }
    stmt->bindInt(4, ttlSeconds);
    return stmt->execute();
}

std::optional<AuthIdentity> AuthSessionRepository::findValid(const std::string& tokenHash) {
    auto stmt = QuizGame::Database::getInstance().prepare(
        "SELECT s.user_id, s.guest_name, u.username, u.role "
        "FROM auth_sessions s LEFT JOIN users u ON u.id = s.user_id "
        "WHERE s.token_hash = ? AND s.expires_at > NOW()");
    stmt->bindString(1, tokenHash);
    auto rows = stmt->executeQuery();
    if (rows.empty()) return std::nullopt;

    const auto& r = rows[0];
    AuthIdentity id;
    const std::string uid = r.count("user_id") ? r.at("user_id") : "";
    if (uid.empty()) {                       // sesi tamu
        id.guestName = r.count("guest_name") ? r.at("guest_name") : "";
        return id;
    }
    id.userId = std::stoi(uid);
    id.username = r.count("username") ? r.at("username") : "";
    id.role = r.count("role") ? r.at("role") : "";
    if (id.username.empty()) return std::nullopt;   // akun sudah dihapus
    return id;
}

bool AuthSessionRepository::remove(const std::string& tokenHash) {
    auto stmt = QuizGame::Database::getInstance().prepare(
        "DELETE FROM auth_sessions WHERE token_hash = ?");
    stmt->bindString(1, tokenHash);
    return stmt->execute();
}

void AuthSessionRepository::purgeExpired() {
    auto stmt = QuizGame::Database::getInstance().prepare(
        "DELETE FROM auth_sessions WHERE expires_at <= NOW()");
    stmt->execute();
}