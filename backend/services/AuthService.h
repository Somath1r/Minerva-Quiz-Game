#pragma once
#ifndef AUTH_SERVICE_H
#define AUTH_SERVICE_H

#include "../interfaces/IPasswordHasher.h"
#include "../models/User.h"
#include "../repositories/UserRepository.h"
#include "../repositories/AuthSessionRepository.h"
#include "../security/RateLimiter.h"
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// =========================================================================
// CLASS & ABSTRAKSI: AuthService
// Seluruh logika login ada di sini: registrasi, login, tamu, logout, cek sesi,
// dan pengelolaan peran. Handler HTTP hanya memanggil method di bawah ini.
// Konsep OOP: Abstraksi + Dependency Injection (hasher disuntikkan lewat
// interface IPasswordHasher, jadi bisa diganti/dipalsukan saat tes).
// =========================================================================

enum class AuthStatus
{
    Ok,
    InvalidInput,
    UsernameTaken,
    BadCredentials,
    RateLimited,
    Unavailable,
    Error
};

struct AuthResult
{
    AuthStatus status = AuthStatus::Error;
    std::string message;        // pesan aman untuk ditampilkan ke pengguna
    std::string field;          // field yang bermasalah (untuk InvalidInput)
    std::string token;          // token mentah (hanya ada saat sukses)
    int ttlSeconds = 0;         // masa berlaku cookie
    int retryAfterSeconds = 0;  // untuk RateLimited
    std::unique_ptr<User> user; // pengguna yang berhasil masuk
};

enum class RoleChangeStatus
{
    Ok,
    NotFound,
    InvalidRole,
    LastAdmin,
    Error
};
enum class DeleteUserStatus
{
    Ok,
    NotFound,
    Self,
    Error
};

class AuthService
{
public:
    AuthService(IPasswordHasher &hasher, int sessionHours = 8, int guestHours = 2);

    // Login butuh MySQL sungguhan (bukan mode in-memory)
    bool isAvailable() const;

    AuthResult registerPlayer(const std::string &username, const std::string &password, const std::string &ip);
    AuthResult login(const std::string &username, const std::string &password, const std::string &ip);
    AuthResult guestLogin(const std::string &name, const std::string &ip);

    // Mengembalikan pengguna (Admin/Player/Guest) untuk token, atau nullptr
    std::unique_ptr<User> authenticate(const std::string &token);
    void logout(const std::string &token);

    // Membuat admin pertama dari konfigurasi bila belum ada admin sama sekali
    void seedAdmin(const std::string &username, const std::string &password);

    std::vector<UserAccount> listUsers();
    RoleChangeStatus changeRole(const User &actor, int targetId, Role newRole);
    DeleteUserStatus deleteUser(const User &actor, int targetId);
    // ---- aturan murni (mudah diuji tanpa database) ----
    static bool isValidUsername(const std::string &username);
    static bool isValidPassword(const std::string &password);
    static std::string cleanGuestName(const std::string &raw); // "" jika tidak valid
    static bool wouldRemoveLastAdmin(Role oldRole, Role newRole, int adminCount);
    static std::string hashToken(const std::string &token); // SHA-256 hex
    static std::string generateToken();                     // 32 byte acak, hex

private:
    AuthResult startSession(int userId, const std::string &guestName, bool isGuest);
    static std::string lower(std::string s);

    IPasswordHasher &hasher_;
    UserRepository users_;
    AuthSessionRepository sessions_;
    int sessionSeconds_;
    int guestSeconds_;
    std::string dummyHash_;                // dipakai agar waktu login tidak membocorkan keberadaan akun
    RateLimiter loginPerUser_{5, 15 * 60}; // 5 gagal / 15 menit per (IP + username)
    RateLimiter loginPerIp_{30, 15 * 60};  // 30 gagal / 15 menit per IP
    RateLimiter registerPerIp_{10, 60 * 60};
    RateLimiter guestPerIp_{40, 60 * 60};
    std::mutex adminMutex_; // mencegah dua perubahan peran bersamaan
};
#endif // AUTH_SERVICE_H