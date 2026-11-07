#include "AuthHandlers.h"
#include <string>

namespace QuizGame {

namespace {

// Endpoint auth/admin hanya menerima JSON (menolak form HTML lintas-situs)
bool requireJson(const httplib::Request& req, httplib::Response& res) {
    const std::string ct = req.get_header_value("Content-Type");
    if (ct.rfind("application/json", 0) != 0) {
        AuthGuard::sendError(res, 415, "Content-Type harus application/json.");
        return false;
    }
    return true;
}

bool parseBody(const httplib::Request& req, httplib::Response& res, nlohmann::json& out) {
    try {
        out = nlohmann::json::parse(req.body);
        if (!out.is_object()) throw std::runtime_error("bukan objek");
        return true;
    } catch (...) {
        AuthGuard::sendError(res, 400, "Format JSON tidak valid.");
        return false;
    }
}

// Ambil string dari JSON tanpa melempar bila tipenya salah
std::string strField(const nlohmann::json& j, const char* key) {
    auto it = j.find(key);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : "";
}

// Terjemahkan hasil AuthService ke balasan HTTP
void sendAuthResult(AuthGuard& guard, const httplib::Request& req, httplib::Response& res,
                    AuthResult& r, int okStatus) {
    switch (r.status) {
        case AuthStatus::Ok: {
            AuthGuard::setSessionCookie(req, res, r.token, r.ttlSeconds);
            AuthGuard::sendJson(res, okStatus, r.user->toJson());
            return;
        }
        case AuthStatus::InvalidInput:   AuthGuard::sendError(res, 400, r.message, r.field); return;
        case AuthStatus::UsernameTaken:  AuthGuard::sendError(res, 409, r.message, r.field); return;
        case AuthStatus::BadCredentials: AuthGuard::sendError(res, 401, r.message); return;
        case AuthStatus::RateLimited:
            res.set_header("Retry-After", std::to_string(r.retryAfterSeconds));
            AuthGuard::sendError(res, 429, r.message);
            return;
        case AuthStatus::Unavailable:    AuthGuard::sendError(res, 503, r.message); return;
        case AuthStatus::Error:          break;
    }
    AuthGuard::sendError(res, 500, r.message.empty() ? "Terjadi kesalahan di server." : r.message);
    (void)guard;
}

} // namespace

void AuthHandlers::registerRoutes(httplib::Server& svr, AuthGuard& guard) {
    AuthService& auth = guard.service();

    svr.Post("/api/auth/register", [&guard, &auth](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!requireJson(req, res) || !parseBody(req, res, body)) return;
        AuthResult r = auth.registerPlayer(strField(body, "username"), strField(body, "password"),
                                           AuthGuard::clientIp(req));
        sendAuthResult(guard, req, res, r, 201);
    });

    svr.Post("/api/auth/login", [&guard, &auth](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!requireJson(req, res) || !parseBody(req, res, body)) return;
        AuthResult r = auth.login(strField(body, "username"), strField(body, "password"),
                                  AuthGuard::clientIp(req));
        sendAuthResult(guard, req, res, r, 200);
    });

    svr.Post("/api/auth/guest", [&guard, &auth](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!requireJson(req, res) || !parseBody(req, res, body)) return;
        AuthResult r = auth.guestLogin(strField(body, "name"), AuthGuard::clientIp(req));
        sendAuthResult(guard, req, res, r, 200);
    });

    svr.Post("/api/auth/logout", [&auth](const httplib::Request& req, httplib::Response& res) {
        auth.logout(AuthGuard::readCookie(req, AuthGuard::kCookieName));
        AuthGuard::clearSessionCookie(req, res);
        AuthGuard::sendJson(res, 200, {{"message", "Berhasil keluar."}});
    });

    svr.Get("/api/auth/me", [&guard](const httplib::Request& req, httplib::Response& res) {
        auto user = guard.currentUser(req);
        if (!user) { AuthGuard::sendError(res, 401, "Belum masuk."); return; }
        AuthGuard::sendJson(res, 200, user->toJson());
    });

    // ---------------- khusus admin ----------------
    svr.Get("/api/admin/users", [&guard, &auth](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& u : auth.listUsers()) arr.push_back(u.toJson());
        AuthGuard::sendJson(res, 200, arr);
    });

    svr.Patch(R"(/api/admin/users/(\d+)/role)", [&guard, &auth](const httplib::Request& req, httplib::Response& res) {
        auto admin = guard.requireAdmin(req, res);
        if (!admin) return;
        nlohmann::json body;
        if (!requireJson(req, res) || !parseBody(req, res, body)) return;

        auto newRole = roleFromString(strField(body, "role"));
        if (!newRole || *newRole == Role::Guest) {
            AuthGuard::sendError(res, 400, "Role harus 'admin' atau 'player'.", "role");
            return;
        }
        int targetId = 0;
        try { targetId = std::stoi(req.matches[1]); }
        catch (...) { AuthGuard::sendError(res, 400, "ID pengguna tidak valid."); return; }

        switch (auth.changeRole(*admin, targetId, *newRole)) {
            case RoleChangeStatus::Ok:
                AuthGuard::sendJson(res, 200, {{"message", "Peran berhasil diubah."}});
                return;
            case RoleChangeStatus::NotFound:
                AuthGuard::sendError(res, 404, "Pengguna tidak ditemukan."); return;
            case RoleChangeStatus::InvalidRole:
                AuthGuard::sendError(res, 400, "Role tidak valid.", "role"); return;
            case RoleChangeStatus::LastAdmin:
                AuthGuard::sendError(res, 409, "Tidak bisa menurunkan admin terakhir."); return;
            case RoleChangeStatus::Error: break;
        }
        AuthGuard::sendError(res, 500, "Gagal mengubah peran.");
    });

    svr.Delete(R"(/api/admin/users/(\d+))", [&guard, &auth](const httplib::Request& req, httplib::Response& res) {
        auto admin = guard.requireAdmin(req, res);
        if (!admin) return;
        int targetId = 0;
        try { targetId = std::stoi(req.matches[1]); }
        catch (...) { AuthGuard::sendError(res, 400, "ID pengguna tidak valid."); return; }

        switch (auth.deleteUser(*admin, targetId)) {
            case DeleteUserStatus::Ok:
                AuthGuard::sendJson(res, 200, {{"message", "Akun dihapus."}});
                return;
            case DeleteUserStatus::NotFound:
                AuthGuard::sendError(res, 404, "Pengguna tidak ditemukan."); return;
            case DeleteUserStatus::Self:
                AuthGuard::sendError(res, 409, "Tidak bisa menghapus akunmu sendiri."); return;
            case DeleteUserStatus::Error: break;
        }
        AuthGuard::sendError(res, 500, "Gagal menghapus akun.");
    });
}

} // namespace QuizGame