#pragma once
#ifndef AUTH_SESSION_REPOSITORY_H
#define AUTH_SESSION_REPOSITORY_H

#include <optional>
#include <string>

// =========================================================================
// REPOSITORY: AuthSessionRepository
// Menyimpan sesi login. Yang disimpan di database adalah HASH (SHA-256) dari
// token, bukan token aslinya: kalau database bocor, token tidak bisa dipakai.
// =========================================================================

// Identitas hasil pencarian sesi yang masih berlaku
struct AuthIdentity {
    int userId = 0;            // 0 = tamu
    std::string username;      // kosong untuk tamu
    std::string role;          // "admin" / "player" (kosong untuk tamu)
    std::string guestName;     // nama tamu
};

class AuthSessionRepository {
public:
    // userId <= 0 berarti sesi tamu (guestName dipakai)
    bool create(const std::string& tokenHash, int userId, const std::string& guestName, int ttlSeconds);
    std::optional<AuthIdentity> findValid(const std::string& tokenHash);
    bool remove(const std::string& tokenHash);
    void purgeExpired();
};

#endif // AUTH_SESSION_REPOSITORY_H