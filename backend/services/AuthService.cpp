#include "AuthService.h"
#include "../db.h"
#include <sodium.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <iostream>

// -------------------------------------------------------------------------
// Aturan murni
// -------------------------------------------------------------------------
bool AuthService::isValidUsername(const std::string& u) {
    if (u.size() < 3 || u.size() > 20) return false;
    for (unsigned char c : u) {
        if (!(std::isalnum(c) || c == '_')) return false;
    }
    return true;
}

bool AuthService::isValidPassword(const std::string& p) {
    return p.size() >= 8 && p.size() <= 72;
}

static size_t utf8Length(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++;
    return n;
}

std::string AuthService::cleanGuestName(const std::string& raw) {
    size_t b = raw.find_first_not_of(" \t");
    if (b == std::string::npos) return "";
    size_t e = raw.find_last_not_of(" \t");
    std::string s = raw.substr(b, e - b + 1);
    for (unsigned char c : s) {
        if (c < 0x20 || c == 0x7F || c == '<' || c == '>') return "";
    }
    size_t len = utf8Length(s);
    if (len < 2 || len > 20 || s.size() > 80) return "";
    return s;
}

bool AuthService::wouldRemoveLastAdmin(Role oldRole, Role newRole, int adminCount) {
    return oldRole == Role::Admin && newRole != Role::Admin && adminCount <= 1;
}

std::string AuthService::generateToken() {
    unsigned char buf[32];
    randombytes_buf(buf, sizeof(buf));
    char hex[65];
    sodium_bin2hex(hex, sizeof(hex), buf, sizeof(buf));
    return std::string(hex);
}

std::string AuthService::hashToken(const std::string& token) {
    unsigned char out[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(out, reinterpret_cast<const unsigned char*>(token.data()), token.size());
    char hex[crypto_hash_sha256_BYTES * 2 + 1];
    sodium_bin2hex(hex, sizeof(hex), out, sizeof(out));
    return std::string(hex);
}

std::string AuthService::lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

// -------------------------------------------------------------------------
// Konstruktor & utilitas
// -------------------------------------------------------------------------
AuthService::AuthService(IPasswordHasher& hasher, int sessionHours, int guestHours)
    : hasher_(hasher),
      sessionSeconds_(std::max(1, sessionHours) * 3600),
      guestSeconds_(std::max(1, guestHours) * 3600) {
    dummyHash_ = hasher_.hash("password-palsu-untuk-menyamakan-waktu");
}

bool AuthService::isAvailable() const {
    return !QuizGame::Database::getInstance().isUsingFallback();
}

AuthResult AuthService::startSession(int userId, const std::string& guestName, bool isGuest) {
    AuthResult r;
    // bersihkan sesi kedaluwarsa paling sering sekali per 10 menit
    static std::atomic<long long> lastPurge{0};
    long long now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if (now - lastPurge.load() > 600) { lastPurge = now; sessions_.purgeExpired(); }

    r.token = generateToken();
    r.ttlSeconds = isGuest ? guestSeconds_ : sessionSeconds_;
    if (!sessions_.create(hashToken(r.token), userId, guestName, r.ttlSeconds)) {
        r.status = AuthStatus::Error;
        r.message = "Gagal membuat sesi login.";
        r.token.clear();
        return r;
    }
    r.status = AuthStatus::Ok;
    return r;
}

// -------------------------------------------------------------------------
// Registrasi / login / tamu
// -------------------------------------------------------------------------
AuthResult AuthService::registerPlayer(const std::string& username, const std::string& password,
                                       const std::string& ip) {
    AuthResult r;
    if (!isAvailable()) { r.status = AuthStatus::Unavailable; r.message = "Fitur login membutuhkan database MySQL yang aktif."; return r; }

    int wait = 0;
    if (registerPerIp_.isBlocked(ip, wait)) {
        r.status = AuthStatus::RateLimited; r.retryAfterSeconds = wait;
        r.message = "Terlalu banyak pendaftaran. Coba lagi nanti.";
        return r;
    }
    registerPerIp_.recordFailure(ip);   // setiap percobaan dihitung

    if (!isValidUsername(username)) {
        r.status = AuthStatus::InvalidInput; r.field = "username";
        r.message = "Username 3-20 karakter: huruf, angka, atau _";
        return r;
    }
    if (!isValidPassword(password)) {
        r.status = AuthStatus::InvalidInput; r.field = "password";
        r.message = "Password harus 8-72 karakter.";
        return r;
    }
    if (users_.findByUsername(username)) {
        r.status = AuthStatus::UsernameTaken; r.field = "username";
        r.message = "Username sudah dipakai.";
        return r;
    }

    // Peran SELALU player: klien tidak bisa memilih peran
    UserAccount account(0, username, hasher_.hash(password), Role::Player);
    if (!users_.save(account)) {
        // kemungkinan balapan dua pendaftaran dengan username sama
        if (users_.findByUsername(username)) {
            r.status = AuthStatus::UsernameTaken; r.field = "username";
            r.message = "Username sudah dipakai.";
        } else {
            r.status = AuthStatus::Error; r.message = "Gagal menyimpan akun.";
        }
        return r;
    }

    AuthResult s = startSession(account.getId(), "", false);
    s.user = UserFactory::create(Role::Player, account.getId(), account.getUsername());
    return s;
}

AuthResult AuthService::login(const std::string& username, const std::string& password, const std::string& ip) {
    AuthResult r;
    if (!isAvailable()) { r.status = AuthStatus::Unavailable; r.message = "Fitur login membutuhkan database MySQL yang aktif."; return r; }

    const std::string userKey = ip + "|" + lower(username);
    int wait = 0;
    if (loginPerUser_.isBlocked(userKey, wait) || loginPerIp_.isBlocked(ip, wait)) {
        r.status = AuthStatus::RateLimited; r.retryAfterSeconds = wait;
        r.message = "Terlalu banyak percobaan. Tunggu sebentar lalu coba lagi.";
        return r;
    }

    std::optional<UserAccount> account;
    if (username.size() <= 20) account = users_.findByUsername(username);

    // Verifikasi SELALU dilakukan (pada hash palsu bila akun tidak ada) agar waktu respons sama
    const std::string& hashToCheck = account ? account->getPasswordHash() : dummyHash_;
    const bool passwordOk = password.size() <= 72 && hasher_.verify(hashToCheck, password);

    if (!account || !passwordOk) {
        loginPerUser_.recordFailure(userKey);
        loginPerIp_.recordFailure(ip);
        r.status = AuthStatus::BadCredentials;
        r.message = "Username atau password salah.";   // sengaja umum
        return r;
    }

    loginPerUser_.reset(userKey);
    AuthResult s = startSession(account->getId(), "", false);
    s.user = UserFactory::create(account->getRole(), account->getId(), account->getUsername());
    return s;
}

AuthResult AuthService::guestLogin(const std::string& name, const std::string& ip) {
    AuthResult r;
    if (!isAvailable()) { r.status = AuthStatus::Unavailable; r.message = "Fitur login membutuhkan database MySQL yang aktif."; return r; }

    int wait = 0;
    if (guestPerIp_.isBlocked(ip, wait)) {
        r.status = AuthStatus::RateLimited; r.retryAfterSeconds = wait;
        r.message = "Terlalu banyak permintaan. Coba lagi nanti.";
        return r;
    }
    guestPerIp_.recordFailure(ip);

    const std::string clean = cleanGuestName(name);
    if (clean.empty()) {
        r.status = AuthStatus::InvalidInput; r.field = "guestName";
        r.message = "Nama tamu 2-20 karakter (tanpa tanda < atau >).";
        return r;
    }
    AuthResult s = startSession(0, clean, true);
    s.user = UserFactory::create(Role::Guest, 0, clean);
    return s;
}

// -------------------------------------------------------------------------
// Sesi
// -------------------------------------------------------------------------
std::unique_ptr<User> AuthService::authenticate(const std::string& token) {
    if (token.size() != 64 || !isAvailable()) return nullptr;
    auto identity = sessions_.findValid(hashToken(token));
    if (!identity) return nullptr;
    if (identity->userId == 0) return UserFactory::create(Role::Guest, 0, identity->guestName);
    // Peran dibaca dari database setiap request: perubahan peran langsung berlaku
    return UserFactory::create(roleFromString(identity->role).value_or(Role::Player),
                               identity->userId, identity->username);
}

void AuthService::logout(const std::string& token) {
    if (token.size() != 64 || !isAvailable()) return;
    sessions_.remove(hashToken(token));
}

// -------------------------------------------------------------------------
// Admin
// -------------------------------------------------------------------------
void AuthService::seedAdmin(const std::string& username, const std::string& password) {
    if (!isAvailable()) return;
    std::lock_guard<std::mutex> lock(adminMutex_);
    if (users_.countAdmins() > 0) return;

    if (!isValidUsername(username) || !isValidPassword(password)) {
        std::cout << "[Auth] Belum ada admin. Isi ADMIN_USERNAME & ADMIN_PASSWORD (env) atau bagian "
                     "\"auth\" di config.json (username 3-20 karakter, password 8-72) lalu jalankan ulang server."
                  << std::endl;
        return;
    }
    if (users_.findByUsername(username)) {
        // Tidak otomatis menaikkan akun yang sudah ada jadi admin (bisa dibajak orang yang
        // mendaftar lebih dulu dengan username itu). Pilih username admin yang belum dipakai.
        std::cout << "[Auth] Username admin '" << username << "' sudah dipakai sebagai pemain. "
                     "Ganti ADMIN_USERNAME dengan nama lain." << std::endl;
        return;
    }
    UserAccount admin(0, username, hasher_.hash(password), Role::Admin);
    if (users_.save(admin)) std::cout << "[Auth] Admin pertama '" << username << "' dibuat." << std::endl;
    else std::cerr << "[Auth] Gagal membuat admin pertama." << std::endl;
}

std::vector<UserAccount> AuthService::listUsers() {
    return isAvailable() ? users_.findAll() : std::vector<UserAccount>{};
}

RoleChangeStatus AuthService::changeRole(const User& actor, int targetId, Role newRole) {
    if (!actor.canManageQuizzes()) return RoleChangeStatus::Error;   // hanya admin (lapis kedua)
    if (newRole == Role::Guest) return RoleChangeStatus::InvalidRole;

    std::lock_guard<std::mutex> lock(adminMutex_);
    auto target = users_.findById(targetId);
    if (!target) return RoleChangeStatus::NotFound;

    const Role oldRole = target->getRole();
    if (oldRole == newRole) return RoleChangeStatus::Ok;
    if (wouldRemoveLastAdmin(oldRole, newRole, users_.countAdmins())) return RoleChangeStatus::LastAdmin;

    if (!users_.updateRole(targetId, newRole)) return RoleChangeStatus::Error;
    users_.logRoleChange(actor.getId(), targetId, oldRole, newRole);
    return RoleChangeStatus::Ok;
}


DeleteUserStatus AuthService::deleteUser(const User& actor, int targetId) {
    if (!actor.canManageQuizzes()) return DeleteUserStatus::Error;   // hanya admin (lapis kedua)
    if (actor.getId() == targetId) return DeleteUserStatus::Self;

    std::lock_guard<std::mutex> lock(adminMutex_);
    if (!users_.findById(targetId)) return DeleteUserStatus::NotFound;
    return users_.removeWithData(targetId) ? DeleteUserStatus::Ok : DeleteUserStatus::Error;
}