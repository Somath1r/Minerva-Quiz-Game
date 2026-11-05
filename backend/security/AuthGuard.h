#pragma once
#ifndef AUTH_GUARD_H
#define AUTH_GUARD_H

#include "../include/httplib.h"
#include "../models/User.h"
#include "../services/AuthService.h"
#include <memory>
#include <string>

// =========================================================================
// CLASS: AuthGuard
// "Satpam" untuk route. Dipanggil di awal handler:
//     auto admin = guard.requireAdmin(req, res);
//     if (!admin) return;           // balasan 401/403 sudah dikirim
// Pengecekan peran memakai polimorfisme: user->canManageQuizzes().
// =========================================================================

class AuthGuard {
public:
    static constexpr const char* kCookieName = "qg_session";

    explicit AuthGuard(AuthService& service) : service_(service) {}

    AuthService& service() { return service_; }

    // Pengguna saat ini (Admin/Player/Guest) atau nullptr bila tidak ada sesi valid
    std::unique_ptr<User> currentUser(const httplib::Request& req);

    // Wajib login (tamu juga dihitung login). 401 jika tidak.
    std::unique_ptr<User> requireLogin(const httplib::Request& req, httplib::Response& res);

    // Wajib admin. 401 jika belum login, 403 jika bukan admin.
    std::unique_ptr<User> requireAdmin(const httplib::Request& req, httplib::Response& res);

    // ---- utilitas ----
    static std::string readCookie(const httplib::Request& req, const std::string& name);
    static std::string clientIp(const httplib::Request& req);
    static void sendError(httplib::Response& res, int status, const std::string& message,
                          const std::string& field = "");
    static void sendJson(httplib::Response& res, int status, const nlohmann::json& body);
    static void setSessionCookie(const httplib::Request& req, httplib::Response& res,
                                 const std::string& token, int maxAgeSeconds);
    static void clearSessionCookie(const httplib::Request& req, httplib::Response& res);

private:
    AuthService& service_;
};

#endif // AUTH_GUARD_H