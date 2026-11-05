#pragma once
#ifndef AUTH_HANDLERS_H
#define AUTH_HANDLERS_H

#include "../include/httplib.h"
#include "../security/AuthGuard.h"

// =========================================================================
// AUTH HANDLERS: endpoint login & pengelolaan pengguna
//   POST  /api/auth/register      daftar sebagai pemain
//   POST  /api/auth/login         masuk
//   POST  /api/auth/guest         masuk sebagai tamu
//   POST  /api/auth/logout        keluar
//   GET   /api/auth/me            siapa saya
//   GET   /api/admin/users              (admin) daftar pengguna
//   PATCH /api/admin/users/{id}/role    (admin) ubah peran
// =========================================================================

namespace QuizGame {

class AuthHandlers {
public:
    static void registerRoutes(httplib::Server& svr, AuthGuard& guard);
};

} // namespace QuizGame

#endif // AUTH_HANDLERS_H