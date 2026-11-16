#include <iostream>
#include <csignal>
#include <algorithm>
#include <cctype>
#include <exception>
#include <stdexcept>
#include "config.h"
#include "db.h"
#include "include/httplib.h"
#include "handlers/ApiHandlers.h"
#include "handlers/AuthHandlers.h"
#include "repositories/AuthSchema.h"
#include "security/SodiumPasswordHasher.h"
#include "security/AuthGuard.h"
#include "services/AuthService.h"

// =========================================================================
// MAIN ENTRY POINT: Quiz Game Backend Server (C++17)
// Menjalankan HTTP REST API Server dan menyajikan file statis frontend
// =========================================================================

static httplib::Server g_server;

void handleSignal(int signal) {
    std::cout << "\n[Server] Menerima sinyal shutdown (" << signal << "). Menghentikan server..." << std::endl;
    g_server.stop();
}

// Origin = "http://host:port" -> ambil "host:port" (huruf kecil)
static std::string hostOfOrigin(std::string origin) {
    size_t scheme = origin.find("://");
    if (scheme != std::string::npos) origin = origin.substr(scheme + 3);
    size_t slash = origin.find('/');
    if (slash != std::string::npos) origin = origin.substr(0, slash);
    std::transform(origin.begin(), origin.end(), origin.begin(), [](unsigned char c) { return std::tolower(c); });
    return origin;
}

// Pengamanan lapisan HTTP: batas ukuran/waktu, anti-CSRF, header keamanan
static void configureSecurity(httplib::Server& svr) {
    svr.set_payload_max_length(600 * 1024);         // body maksimal 600 KB (gambar soal maks 512 KB)
    svr.set_read_timeout(10, 0);                    // klien lambat diputus (anti slowloris)
    svr.set_write_timeout(10, 0);
    svr.set_keep_alive_max_count(20);
    svr.new_task_queue = [] { return new httplib::ThreadPool(16); };   // jumlah thread dibatasi

    // Anti-CSRF: permintaan yang mengubah data wajib berasal dari situs ini sendiri
    svr.set_pre_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        const bool changesData = req.method == "POST" || req.method == "PUT" ||
                                 req.method == "PATCH" || req.method == "DELETE";
        if (changesData && req.has_header("Origin")) {
            const std::string originHost = hostOfOrigin(req.get_header_value("Origin"));
            std::string host = req.get_header_value("Host");
            std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return std::tolower(c); });
            if (originHost != host) {
                res.status = 403;
                res.set_content("{\"error\":\"Permintaan lintas-situs ditolak.\"}", "application/json");
                return httplib::Server::HandlerResponse::Handled;
            }
        }
        return httplib::Server::HandlerResponse::Unhandled;
    });

    // Header keamanan di setiap balasan
    svr.set_post_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        res.set_header("X-Content-Type-Options", "nosniff");
        res.set_header("X-Frame-Options", "DENY");
        res.set_header("Referrer-Policy", "same-origin");
        // 'unsafe-inline' dipertahankan supaya skrip/gaya inline di halaman yang ada tetap jalan.
        // Untuk memperketat: pindahkan skrip inline ke file .js lalu hapus 'unsafe-inline' di script-src.
        res.set_header("Content-Security-Policy",
            "default-src 'self'; script-src 'self' 'unsafe-inline'; "
            "style-src 'self' 'unsafe-inline' https://fonts.googleapis.com; "
            "font-src 'self' https://fonts.gstatic.com; img-src 'self' data:; connect-src 'self'; "
            "object-src 'none'; base-uri 'self'; form-action 'self'; frame-ancestors 'none'");
        if (req.path.rfind("/api/", 0) == 0) res.set_header("Cache-Control", "no-store");
    });

    // Kesalahan tak terduga: jangan bocorkan detail internal ke klien
    svr.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr ep) {
        try { if (ep) std::rethrow_exception(ep); }
        catch (const std::out_of_range&) {   // ID di URL terlalu besar: anggap tidak ada
            res.status = 404;
            res.set_content("{\"error\":\"Data tidak ditemukan.\"}", "application/json");
            return;
        }
        catch (...) {}
        res.status = 500;
        res.set_content("{\"error\":\"Terjadi kesalahan di server.\"}", "application/json");
    });
}

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;
    std::cout << "==========================================================" << std::endl;
    std::cout << "       ARCADE QUIZ GAME - C++17 OOP BACKEND SERVER        " << std::endl;
    std::cout << "==========================================================" << std::endl;

    // Pasang handler sinyal termination (Ctrl+C)
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    // 1. Muat Konfigurasi dari config.json / default
    auto& configMgr = QuizGame::ConfigManager::getInstance();
    const auto& dbConfig = configMgr.getDbConfig();
    const auto& gameConfig = configMgr.getGameConfig();
    const auto& authConfig = configMgr.getAuthConfig();

    std::cout << "[Config] Database Target: " << dbConfig.host << ":" << dbConfig.port
              << " (DB: " << dbConfig.database << ", User: " << dbConfig.user << ")" << std::endl;
    std::cout << "[Config] Damage per soal salah: " << gameConfig.defaultHp << " / jumlah soal (otomatis)" << std::endl;
    std::cout << "[Config] Frontend Folder: " << gameConfig.frontendDir << std::endl;

    // 2. Inisialisasi Koneksi Database
    QuizGame::Database::getInstance().initialize(dbConfig);

    // 3. Siapkan sistem login (tabel, hasher, admin pertama)
    SodiumPasswordHasher hasher;
    AuthService authService(hasher, authConfig.sessionHours, authConfig.guestHours);
    AuthGuard guard(authService);
    if (AuthSchema::ensure()) {
        authService.seedAdmin(authConfig.adminUsername, authConfig.adminPassword);
        std::cout << "[Auth] Sistem login AKTIF." << std::endl;
    } else {
        std::cout << "[Auth] !!! Sistem login NON-AKTIF (butuh database MySQL yang aktif). "
                     "Endpoint /api/auth/* akan membalas 503." << std::endl;
    }

    // 4. Pengamanan HTTP, lalu daftarkan seluruh route
    configureSecurity(g_server);
    QuizGame::AuthHandlers::registerRoutes(g_server, guard);
    QuizGame::ApiHandlers::registerRoutes(g_server, guard);

    // 5. Layani File Statis Frontend (HTML, CSS, JS, Assets)
    if (!g_server.set_mount_point("/", gameConfig.frontendDir)) {
        std::cerr << "[Error] Folder frontend '" << gameConfig.frontendDir << "' tidak ditemukan." << std::endl;
    }

    std::cout << "----------------------------------------------------------" << std::endl;
    std::cout << " [OK] Server siap berjalan!" << std::endl;
    std::cout << " -> Akses Game:    http://localhost:" << gameConfig.serverPort << "/index.html" << std::endl;
    std::cout << " -> Halaman Login: http://localhost:" << gameConfig.serverPort << "/login.html" << std::endl;
    std::cout << " -> Akses Admin:   http://localhost:" << gameConfig.serverPort << "/admin.html" << std::endl;
    std::cout << " -> Tekan Ctrl + C di terminal untuk menghentikan server." << std::endl;
    std::cout << "----------------------------------------------------------" << std::endl;

    // 6. Jalankan Server Loop
    bool success = g_server.listen(gameConfig.bindHost, gameConfig.serverPort);
    if (!success) {
        std::cerr << "[Error] Gagal menjalankan server pada port " << gameConfig.serverPort << std::endl;
        return 1;
    }

    std::cout << "[Server] Server telah berhenti dengan aman." << std::endl;
    return 0;
}