#include "AuthGuard.h"

std::string AuthGuard::readCookie(const httplib::Request& req, const std::string& name) {
    const std::string header = req.get_header_value("Cookie");
    size_t pos = 0;
    while (pos < header.size()) {
        size_t end = header.find(';', pos);
        if (end == std::string::npos) end = header.size();
        std::string part = header.substr(pos, end - pos);
        size_t b = part.find_first_not_of(" \t");
        if (b != std::string::npos) {
            part = part.substr(b);
            size_t eq = part.find('=');
            if (eq != std::string::npos && part.substr(0, eq) == name) return part.substr(eq + 1);
        }
        pos = end + 1;
    }
    return "";
}

std::string AuthGuard::clientIp(const httplib::Request& req) {
    // Sengaja TIDAK memakai X-Forwarded-For: header itu bisa dipalsukan klien
    // sehingga pembatas percobaan login mudah dilewati.
    return req.remote_addr;
}

void AuthGuard::sendJson(httplib::Response& res, int status, const nlohmann::json& body) {
    res.status = status;
    res.set_content(body.dump(), "application/json; charset=utf-8");
}

void AuthGuard::sendError(httplib::Response& res, int status, const std::string& message,
                          const std::string& field) {
    nlohmann::json j;
    j["error"] = message;
    if (!field.empty()) j["field"] = field;
    sendJson(res, status, j);
}

void AuthGuard::setSessionCookie(const httplib::Request& req, httplib::Response& res,
                                 const std::string& token, int maxAgeSeconds) {
    std::string cookie = std::string(kCookieName) + "=" + token +
                         "; Path=/; HttpOnly; SameSite=Strict; Max-Age=" + std::to_string(maxAgeSeconds);
    // "Secure" hanya bila lewat HTTPS (mis. di belakang reverse proxy). Di http biasa
    // browser akan menolak cookie bertanda Secure, jadi tidak boleh dipaksa.
    if (req.get_header_value("X-Forwarded-Proto") == "https") cookie += "; Secure";
    res.set_header("Set-Cookie", cookie);
}

void AuthGuard::clearSessionCookie(const httplib::Request& req, httplib::Response& res) {
    setSessionCookie(req, res, "deleted", 0);
}

std::unique_ptr<User> AuthGuard::currentUser(const httplib::Request& req) {
    const std::string token = readCookie(req, kCookieName);
    if (token.empty()) return nullptr;
    return service_.authenticate(token);
}

std::unique_ptr<User> AuthGuard::requireLogin(const httplib::Request& req, httplib::Response& res) {
    auto user = currentUser(req);
    if (!user) sendError(res, 401, "Silakan masuk terlebih dahulu.");
    return user;
}

std::unique_ptr<User> AuthGuard::requireAdmin(const httplib::Request& req, httplib::Response& res) {
    auto user = currentUser(req);
    if (!user) { sendError(res, 401, "Silakan masuk terlebih dahulu."); return nullptr; }
    if (!user->canManageQuizzes()) {                      // polimorfisme: Admin -> true, lainnya -> false
        sendError(res, 403, "Hanya admin yang boleh melakukan ini.");
        return nullptr;
    }
    return user;
}