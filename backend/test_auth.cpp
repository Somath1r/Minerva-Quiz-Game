#include <iostream>
#include <cstdlib>
#include <ctime>
#include <cctype>
#include <string>
#include "config.h"
#include "db.h"
#include "models/User.h"
#include "security/RateLimiter.h"
#include "security/SodiumPasswordHasher.h"
#include "services/AuthService.h"
#include "repositories/AuthSchema.h"
#include "repositories/UserRepository.h"

// =========================================================================
// TES OTOMATIS FITUR LOGIN
// Memakai CHECK sendiri (bukan assert) supaya tetap berjalan di build Release.
// Bagian yang butuh database MySQL dilewati otomatis bila MySQL tidak aktif.
// Tes database memakai akun sementara ("tes_..."), dan dibersihkan sesudahnya.
// =========================================================================

static int g_failed = 0;
static int g_passed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) { ++g_passed; }                                                \
        else { ++g_failed; std::cerr << "  [GAGAL] " #cond "  (baris " << __LINE__ << ")" << std::endl; } \
    } while (0)

// ------------------------------------------------------------------ tanpa DB
static void testPolymorphicUsers() {
    std::cout << "[TEST] 1. Polimorfisme peran User..." << std::endl;
    auto admin = UserFactory::create(Role::Admin, 1, "bos");
    auto player = UserFactory::create(Role::Player, 2, "budi");
    auto guest = UserFactory::create(Role::Guest, 0, "tamu");

    CHECK(admin->canManageQuizzes() && admin->canPlaySurvival() && admin->canSubmitToLeaderboard());
    CHECK(!player->canManageQuizzes() && player->canPlaySurvival() && player->canSubmitToLeaderboard());
    CHECK(!guest->canManageQuizzes() && !guest->canPlaySurvival() && !guest->canSubmitToLeaderboard());
    CHECK(guest->isGuest() && !player->isGuest());
    CHECK(admin->role() == Role::Admin && player->role() == Role::Player && guest->role() == Role::Guest);
    // JSON pengguna tidak boleh membawa password
    CHECK(!admin->toJson().contains("password_hash"));
    CHECK(roleFromString("admin") == Role::Admin && !roleFromString("root").has_value());
}

static void testPasswordHasher() {
    std::cout << "[TEST] 2. Hash password (Argon2id)..." << std::endl;
    SodiumPasswordHasher hasher;
    IPasswordHasher& h = hasher;     // dipakai lewat interface
    const std::string pw = "rahasia-panjang-123";
    std::string a = h.hash(pw), b = h.hash(pw);
    CHECK(a != pw);
    CHECK(a != b);                   // garam acak -> hash berbeda tiap kali
    CHECK(h.verify(a, pw));
    CHECK(!h.verify(a, "salah-password"));
    CHECK(!h.verify("bukan-hash", pw));
}

static void testValidation() {
    std::cout << "[TEST] 3. Validasi input..." << std::endl;
    CHECK(AuthService::isValidUsername("zaky_01"));
    CHECK(!AuthService::isValidUsername("ab"));
    CHECK(!AuthService::isValidUsername("terlalu_panjang_sekali_namanya"));
    CHECK(!AuthService::isValidUsername("spasi nama"));
    CHECK(!AuthService::isValidUsername("a'; DROP TABLE users;--"));
    CHECK(AuthService::isValidPassword("12345678"));
    CHECK(!AuthService::isValidPassword("1234567"));
    CHECK(!AuthService::isValidPassword(std::string(73, 'x')));
    CHECK(AuthService::cleanGuestName("  Zaky Morgan ") == "Zaky Morgan");
    CHECK(AuthService::cleanGuestName("a").empty());
    CHECK(AuthService::cleanGuestName("<script>").empty());
    CHECK(AuthService::cleanGuestName(std::string(21, 'x')).empty());
}

static void testTokens() {
    std::cout << "[TEST] 4. Token sesi..." << std::endl;
    std::string t1 = AuthService::generateToken(), t2 = AuthService::generateToken();
    CHECK(t1.size() == 64 && t2.size() == 64 && t1 != t2);
    std::string h = AuthService::hashToken(t1);
    CHECK(h.size() == 64 && h != t1);
    CHECK(AuthService::hashToken(t1) == h);       // deterministik
}

static void testRateLimiter() {
    std::cout << "[TEST] 5. Pembatas percobaan login..." << std::endl;
    RateLimiter rl(3, 60);
    int wait = 0;
    CHECK(!rl.isBlocked("ip|budi", wait));
    rl.recordFailure("ip|budi"); rl.recordFailure("ip|budi");
    CHECK(!rl.isBlocked("ip|budi", wait));
    rl.recordFailure("ip|budi");                   // kegagalan ke-3 -> diblokir
    CHECK(rl.isBlocked("ip|budi", wait));
    CHECK(wait > 0 && wait <= 61);
    CHECK(!rl.isBlocked("ip|orang-lain", wait));   // kunci lain tidak terpengaruh
    rl.reset("ip|budi");
    CHECK(!rl.isBlocked("ip|budi", wait));
}

static void testLastAdminRule() {
    std::cout << "[TEST] 6. Aturan admin terakhir..." << std::endl;
    CHECK(AuthService::wouldRemoveLastAdmin(Role::Admin, Role::Player, 1));
    CHECK(!AuthService::wouldRemoveLastAdmin(Role::Admin, Role::Player, 2));
    CHECK(!AuthService::wouldRemoveLastAdmin(Role::Player, Role::Admin, 1));
    CHECK(!AuthService::wouldRemoveLastAdmin(Role::Admin, Role::Admin, 1));
}

// ------------------------------------------------------------------ dengan DB
static void testWithDatabase() {
    auto& cfg = QuizGame::ConfigManager::getInstance();
    QuizGame::Database::getInstance().initialize(cfg.getDbConfig());
    if (QuizGame::Database::getInstance().isUsingFallback() || !AuthSchema::ensure()) {
        std::cout << "[SKIP] Tes database dilewati (MySQL tidak aktif)." << std::endl;
        return;
    }
    std::cout << "[TEST] 7. Alur akun nyata di MySQL (akun sementara)..." << std::endl;

    SodiumPasswordHasher hasher;
    AuthService auth(hasher, 1, 1);
    UserRepository repo;
    const std::string suffix = std::to_string(std::rand() % 1000000);
    const std::string name = "tes_" + suffix;
    const std::string ip = "203.0.113." + std::to_string(std::rand() % 200 + 1);
    const std::string pw = "kata-sandi-aman-1";

    // daftar
    AuthResult reg = auth.registerPlayer(name, pw, ip);
    CHECK(reg.status == AuthStatus::Ok);
    CHECK(reg.user && reg.user->role() == Role::Player);          // selalu player
    CHECK(reg.token.size() == 64);

    // password tidak tersimpan polos
    auto acc = repo.findByUsername(name);
    CHECK(acc.has_value());
    if (acc) {
        CHECK(acc->getPasswordHash().find(pw) == std::string::npos);
        CHECK(acc->getPasswordHash().rfind("$argon2", 0) == 0);
    }

    // username kembar (tanpa membedakan huruf besar/kecil)
    CHECK(auth.registerPlayer(name, pw, ip).status == AuthStatus::UsernameTaken);
    std::string upper = name; for (auto& c : upper) c = std::toupper(static_cast<unsigned char>(c));
    CHECK(auth.registerPlayer(upper, pw, ip).status == AuthStatus::UsernameTaken);

    // sesi dari token
    auto me = auth.authenticate(reg.token);
    CHECK(me && me->getName() == name && me->canSubmitToLeaderboard());
    CHECK(auth.authenticate("salah" + reg.token.substr(5)) == nullptr);
    CHECK(auth.authenticate("") == nullptr);

    // login benar & salah (pesan sama untuk akun ada/tidak ada)
    AuthResult ok = auth.login(name, pw, ip);
    CHECK(ok.status == AuthStatus::Ok);
    AuthResult badPw = auth.login(name, "salah-salah", ip);
    AuthResult noUser = auth.login("tidak_ada_" + suffix, "salah-salah", ip);
    CHECK(badPw.status == AuthStatus::BadCredentials && noUser.status == AuthStatus::BadCredentials);
    CHECK(badPw.message == noUser.message);

    // logout mematikan token
    auth.logout(ok.token);
    CHECK(auth.authenticate(ok.token) == nullptr);

    // tamu
    AuthResult g = auth.guestLogin("Tamu Uji", ip);
    CHECK(g.status == AuthStatus::Ok && g.user && g.user->isGuest());
    CHECK(!g.user->canPlaySurvival() && !g.user->canSubmitToLeaderboard());
    auto gMe = auth.authenticate(g.token);
    CHECK(gMe && gMe->isGuest() && gMe->getName() == "Tamu Uji");
    CHECK(auth.guestLogin("<b>", ip).status == AuthStatus::InvalidInput);

    // batas percobaan: 5 gagal per (IP + username) lalu diblokir, walau password benar
    const std::string ip2 = "198.51.100." + std::to_string(std::rand() % 200 + 1);
    for (int i = 0; i < 5; ++i) auth.login(name, "salah-terus", ip2);
    AuthResult blocked = auth.login(name, pw, ip2);
    CHECK(blocked.status == AuthStatus::RateLimited && blocked.retryAfterSeconds > 0);

    // bersihkan akun sementara
    if (acc) repo.remove(acc->getId());
    CHECK(!repo.findByUsername(name).has_value());
}

int main() {
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    std::cout << "=== TES LOGIN ===" << std::endl;
    testPolymorphicUsers();
    testPasswordHasher();
    testValidation();
    testTokens();
    testRateLimiter();
    testLastAdminRule();
    testWithDatabase();
    std::cout << "\nHasil: " << g_passed << " lulus, " << g_failed << " gagal." << std::endl;
    return g_failed == 0 ? 0 : 1;
}