#include "ApiHandlers.h"
#include <iostream>
#include "../engine/RunEngine.h"
#include "../engine/SurvivalEngine.h"
#include "../engine/LevelRules.h"
#include "../engine/ShopCatalog.h"
#include "../repositories/ShopRepository.h"
#include "../services/ImageStore.h"
#include "../config.h"

namespace QuizGame {

void ApiHandlers::registerRoutes(httplib::Server& svr, AuthGuard& guard) {
    // -----------------------------------------------------------------
    // 1. ENDPOINT KARAKTER
    // -----------------------------------------------------------------
    svr.Get("/api/characters", [](const httplib::Request&, httplib::Response& res) {
        CharacterRepository repo;
        auto characters = repo.findAll();
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& c : characters) {
            auto j = c->toJson();
            const ShopItem* shopItem = ShopCatalog::findCharacter(c->getType());
            j["premium"] = shopItem != nullptr;   // true = harus dibeli di toko (cek kepemilikan lewat GET /api/shop)
            j["shop_id"] = shopItem ? nlohmann::json(shopItem->id) : nlohmann::json(nullptr);
            arr.push_back(j);
        }
        res.set_content(arr.dump(2), "application/json");
    });

    // -----------------------------------------------------------------
    // 2. ENDPOINT KUIS (ADMIN CRUD)
    // -----------------------------------------------------------------
    // GET /api/quizzes -> Ambil seluruh kuis
    svr.Get("/api/quizzes", [](const httplib::Request&, httplib::Response& res) {
        QuizRepository repo;
        auto quizzes = repo.findAll();
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& q : quizzes) {
            arr.push_back(q.toJson());
        }
        res.set_content(arr.dump(2), "application/json");
    });

    // POST /api/quizzes -> Tambah kuis baru
    svr.Post("/api/quizzes", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        try {
            nlohmann::json body = nlohmann::json::parse(req.body);
            std::string title = body.value("title", "");
            std::string desc = body.value("description", "");

            if (title.empty()) {
                res.status = 400;
                res.set_content("{\"error\":\"Judul kuis tidak boleh kosong.\"}", "application/json");
                return;
            }

            Quiz quiz(0, title, desc);
            QuizRepository repo;
            if (repo.save(quiz)) {
                res.status = 201;
                res.set_content(quiz.toJson().dump(2), "application/json");
            } else {
                res.status = 500;
                res.set_content("{\"error\":\"Gagal menyimpan kuis.\"}", "application/json");
            }
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"Format JSON tidak valid.\"}", "application/json");
        }
    });

    // PUT /api/quizzes/:id -> Update kuis
    svr.Put(R"(/api/quizzes/(\d+))", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        try {
            int quizId = std::stoi(req.matches[1]);
            nlohmann::json body = nlohmann::json::parse(req.body);
            std::string title = body.value("title", "");
            std::string desc = body.value("description", "");

            if (title.empty()) {
                res.status = 400;
                res.set_content("{\"error\":\"Judul kuis tidak boleh kosong.\"}", "application/json");
                return;
            }

            QuizRepository repo;
            auto existing = repo.findById(quizId);
            if (!existing) {
                res.status = 404;
                res.set_content("{\"error\":\"Kuis tidak ditemukan.\"}", "application/json");
                return;
            }

            Quiz quiz = *existing;
            quiz.setTitle(title);
            quiz.setDescription(desc);

            if (repo.save(quiz)) {
                res.set_content(quiz.toJson().dump(2), "application/json");
            } else {
                res.status = 500;
                res.set_content("{\"error\":\"Gagal memperbarui kuis.\"}", "application/json");
            }
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"Format request tidak valid.\"}", "application/json");
        }
    });

    // DELETE /api/quizzes/:id -> Hapus kuis
    svr.Delete(R"(/api/quizzes/(\d+))", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        int quizId = std::stoi(req.matches[1]);
        QuizRepository repo;
        if (repo.remove(quizId)) {
            res.set_content("{\"message\":\"Kuis berhasil dihapus.\"}", "application/json");
        } else {
            res.status = 404;
            res.set_content("{\"error\":\"Kuis tidak ditemukan atau gagal dihapus.\"}", "application/json");
        }
    });

    // -----------------------------------------------------------------
    // 3. ENDPOINT PERTANYAAN (QUESTIONS)
    // -----------------------------------------------------------------
    // GET /api/quizzes/:id/questions -> List pertanyaan & opsi (lengkap untuk admin)
    svr.Get(R"(/api/quizzes/(\d+)/questions)", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        int quizId = std::stoi(req.matches[1]);
        QuestionRepository repo;
        auto questions = repo.findByQuizId(quizId);

        nlohmann::json arr = nlohmann::json::array();
        for (const auto& q : questions) {
            arr.push_back(q.toJson(true)); // Include answers for admin
        }
        res.set_content(arr.dump(2), "application/json");
    });

    // POST /api/quizzes/:id/questions -> Tambah pertanyaan dan opsi sekaligus
    svr.Post(R"(/api/quizzes/(\d+)/questions)", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        try {
            int quizId = std::stoi(req.matches[1]);
            nlohmann::json body = nlohmann::json::parse(req.body);
            std::string questionText = body.value("question_text", "");

            if (questionText.empty()) {
                res.status = 400;
                res.set_content("{\"error\":\"Teks pertanyaan tidak boleh kosong.\"}", "application/json");
                return;
            }

            // Validasi Opsi jika dikirim bersamaan
            std::vector<Option> optionsToSave;
            if (body.contains("options") && body["options"].is_array()) {
                size_t optCount = body["options"].size();
                if (optCount < 2 || optCount > 5) {
                    res.status = 400;
                    res.set_content("{\"error\":\"Pilihan jawaban harus antara 2 hingga 5 opsi.\"}", "application/json");
                    return;
                }

                int correctCount = 0;
                for (const auto& optJson : body["options"]) {
                    std::string optText = optJson.value("option_text", "");
                    bool isCorrect = optJson.value("is_correct", false);
                    if (optText.empty()) {
                        res.status = 400;
                        res.set_content("{\"error\":\"Teks opsi jawaban tidak boleh kosong.\"}", "application/json");
                        return;
                    }
                    if (isCorrect) correctCount++;
                    optionsToSave.emplace_back(0, 0, optText, isCorrect);
                }

                if (correctCount != 1) {
                    res.status = 400;
                    res.set_content("{\"error\":\"Harus ada tepat 1 pilihan jawaban yang bernilai benar.\"}", "application/json");
                    return;
                }
            }

            Question q(0, quizId, questionText);
            if (body.contains("difficulty") && !q.setDifficulty(body.value("difficulty", ""))) {
                res.status = 400;
                res.set_content("{\"error\":\"Tingkat kesulitan harus easy, normal, atau hard.\"}", "application/json");
                return;
            }
            if (body.contains("image_url") && !body["image_url"].is_null()) {
                const std::string path = body["image_url"].is_string() ? body["image_url"].get<std::string>() : "?";
                const std::string dir = QuizGame::ConfigManager::getInstance().getGameConfig().frontendDir;
                if (!q.setImageUrl(path) || (!path.empty() && !ImageStore::exists(path, dir))) {
                    res.status = 400;
                    res.set_content("{\"error\":\"Gambar tidak valid. Unggah gambar lewat halaman admin dulu.\"}", "application/json");
                    return;
                }
            }
            QuestionRepository qRepo;
            if (qRepo.save(q)) {
                OptionRepository optRepo;
                for (auto& opt : optionsToSave) {
                    opt.setQuestionId(q.getId());
                    optRepo.save(opt);
                    q.addOption(opt);
                }
                res.status = 201;
                res.set_content(q.toJson(true).dump(2), "application/json");
            } else {
                res.status = 500;
                res.set_content("{\"error\":\"Gagal menyimpan pertanyaan.\"}", "application/json");
            }
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"Format JSON tidak valid.\"}", "application/json");
        }
    });

    // POST /api/quizzes/:id/import -> Impor banyak soal sekaligus (semua valid atau tidak ada yang masuk)
    svr.Post(R"(/api/quizzes/(\d+)/import)", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        auto fail = [&res](int status, const std::string& msg) {
            res.status = status;
            res.set_content(nlohmann::json{{"error", msg}}.dump(), "application/json");
        };
        try {
            int quizId = std::stoi(req.matches[1]);
            QuizRepository quizRepo;
            if (!quizRepo.findById(quizId)) return fail(404, "Kuis tidak ditemukan.");

            nlohmann::json body = nlohmann::json::parse(req.body);
            if (!body.contains("questions") || !body["questions"].is_array() || body["questions"].empty())
                return fail(400, "Kirim array \"questions\" yang tidak kosong.");
            if (body["questions"].size() > 200)
                return fail(400, "Maksimal 200 soal per impor.");

            // Tahap 1: validasi semua soal dulu, tanpa menyimpan apa pun.
            std::vector<Question> toSave;
            int no = 0;
            for (const auto& qj : body["questions"]) {
                ++no;
                std::string prefix = "Soal ke-" + std::to_string(no) + ": ";
                std::string text = qj.value("question_text", "");
                if (text.empty()) return fail(400, prefix + "teks soal kosong.");

                Question q(0, quizId, text);
                if (qj.contains("difficulty") && !q.setDifficulty(qj.value("difficulty", "")))
                    return fail(400, prefix + "tingkat harus easy, normal, atau hard.");

                if (!qj.contains("options") || !qj["options"].is_array()) return fail(400, prefix + "pilihan jawaban tidak ada.");
                size_t n = qj["options"].size();
                if (n < 2 || n > 5) return fail(400, prefix + "pilihan harus 2 sampai 5.");
                int correct = 0;
                for (const auto& oj : qj["options"]) {
                    std::string ot = oj.value("option_text", "");
                    if (ot.empty()) return fail(400, prefix + "ada pilihan yang kosong.");
                    bool ok = oj.value("is_correct", false);
                    if (ok) ++correct;
                    q.addOption(Option(0, 0, ot, ok));
                }
                if (correct != 1) return fail(400, prefix + "harus tepat 1 jawaban benar.");
                toSave.push_back(q);
            }

            // Tahap 2: simpan. Kalau ada yang gagal, hapus soal yang sudah masuk di impor ini.
            QuestionRepository qRepo;
            OptionRepository optRepo;
            std::vector<int> savedIds;
            for (auto& q : toSave) {
                bool ok = qRepo.save(q);
                if (ok) {
                    savedIds.push_back(q.getId());
                    for (auto opt : q.getOptions()) {
                        opt.setQuestionId(q.getId());
                        if (!optRepo.save(opt)) { ok = false; break; }
                    }
                }
                if (!ok) {
                    for (int id : savedIds) qRepo.remove(id);
                    return fail(500, "Gagal menyimpan. Tidak ada soal yang masuk.");
                }
            }
            res.status = 201;
            res.set_content(nlohmann::json{{"imported", savedIds.size()}}.dump(), "application/json");
        } catch (const std::exception&) {
            fail(400, "Format JSON tidak valid.");
        }
    });

    // PUT /api/questions/:id -> Update teks pertanyaan
    svr.Put(R"(/api/questions/(\d+))", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        try {
            int qId = std::stoi(req.matches[1]);
            nlohmann::json body = nlohmann::json::parse(req.body);
            std::string qText = body.value("question_text", "");

            if (qText.empty()) {
                res.status = 400;
                res.set_content("{\"error\":\"Teks pertanyaan tidak boleh kosong.\"}", "application/json");
                return;
            }

            QuestionRepository repo;
            auto existing = repo.findById(qId);
            if (!existing) {
                res.status = 404;
                res.set_content("{\"error\":\"Pertanyaan tidak ditemukan.\"}", "application/json");
                return;
            }

            Question q = *existing;
            q.setQuestionText(qText);
            if (body.contains("difficulty") && !q.setDifficulty(body.value("difficulty", ""))) {
                res.status = 400;
                res.set_content("{\"error\":\"Tingkat kesulitan harus easy, normal, atau hard.\"}", "application/json");
                return;
            }
            if (body.contains("image_url") && !body["image_url"].is_null()) {
                const std::string path = body["image_url"].is_string() ? body["image_url"].get<std::string>() : "?";
                const std::string dir = QuizGame::ConfigManager::getInstance().getGameConfig().frontendDir;
                if (!q.setImageUrl(path) || (!path.empty() && !ImageStore::exists(path, dir))) {
                    res.status = 400;
                    res.set_content("{\"error\":\"Gambar tidak valid. Unggah gambar lewat halaman admin dulu.\"}", "application/json");
                    return;
                }
            }
            if (repo.save(q)) {
                res.set_content(q.toJson(true).dump(2), "application/json");
            } else {
                res.status = 500;
                res.set_content("{\"error\":\"Gagal mengupdate pertanyaan.\"}", "application/json");
            }
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"Format data tidak valid.\"}", "application/json");
        }
    });

    // POST /api/uploads/image -> Unggah gambar soal (admin). Body = isi berkas mentah.
    // Jenis file dicek dari isinya; balasan: {"image_url": "uploads/<hex>.<ext>"}
    svr.Post("/api/uploads/image", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        std::string error;
        const std::string path = ImageStore::save(
            req.body, QuizGame::ConfigManager::getInstance().getGameConfig().frontendDir, error);
        if (path.empty()) {
            res.status = 400;
            res.set_content(nlohmann::json{{"error", error}}.dump(), "application/json");
            return;
        }
        res.status = 201;
        res.set_content(nlohmann::json{{"image_url", path}}.dump(), "application/json");
    });

    // DELETE /api/questions/:id -> Hapus pertanyaan
    svr.Delete(R"(/api/questions/(\d+))", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        int qId = std::stoi(req.matches[1]);
        QuestionRepository repo;
        if (repo.remove(qId)) {
            res.set_content("{\"message\":\"Pertanyaan berhasil dihapus.\"}", "application/json");
        } else {
            res.status = 404;
            res.set_content("{\"error\":\"Pertanyaan tidak ditemukan.\"}", "application/json");
        }
    });

    // -----------------------------------------------------------------
    // 4. ENDPOINT PILIHAN JAWABAN (OPTIONS)
    // -----------------------------------------------------------------
    // POST /api/questions/:id/options -> Tambah opsi ke pertanyaan
    svr.Post(R"(/api/questions/(\d+)/options)", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        try {
            int qId = std::stoi(req.matches[1]);
            OptionRepository optRepo;
            auto currentOptions = optRepo.findByQuestionId(qId);

            if (currentOptions.size() >= 5) {
                res.status = 400;
                res.set_content("{\"error\":\"Jumlah pilihan jawaban maksimal 5 per pertanyaan.\"}", "application/json");
                return;
            }

            nlohmann::json body = nlohmann::json::parse(req.body);
            std::string optText = body.value("option_text", "");
            bool isCorrect = body.value("is_correct", false);

            if (optText.empty()) {
                res.status = 400;
                res.set_content("{\"error\":\"Teks opsi tidak boleh kosong.\"}", "application/json");
                return;
            }

            Option opt(0, qId, optText, isCorrect);
            if (optRepo.save(opt)) {
                res.status = 201;
                res.set_content(opt.toJson(true).dump(2), "application/json");
            } else {
                res.status = 500;
                res.set_content("{\"error\":\"Gagal menyimpan pilihan jawaban.\"}", "application/json");
            }
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"Format JSON tidak valid.\"}", "application/json");
        }
    });

    // PUT /api/options/:id -> Update opsi jawaban
    svr.Put(R"(/api/options/(\d+))", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        try {
            int optId = std::stoi(req.matches[1]);
            OptionRepository optRepo;
            auto existing = optRepo.findById(optId);
            if (!existing) {
                res.status = 404;
                res.set_content("{\"error\":\"Pilihan jawaban tidak ditemukan.\"}", "application/json");
                return;
            }

            nlohmann::json body = nlohmann::json::parse(req.body);
            Option opt = *existing;
            if (body.contains("option_text")) {
                std::string text = body["option_text"].get<std::string>();
                if (!text.empty()) opt.setOptionText(text);
            }
            if (body.contains("is_correct")) {
                opt.setIsCorrect(body["is_correct"].get<bool>());
            }

            if (optRepo.save(opt)) {
                res.set_content(opt.toJson(true).dump(2), "application/json");
            } else {
                res.status = 500;
                res.set_content("{\"error\":\"Gagal mengupdate opsi.\"}", "application/json");
            }
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"Format JSON tidak valid.\"}", "application/json");
        }
    });

    // DELETE /api/options/:id -> Hapus opsi jawaban
    svr.Delete(R"(/api/options/(\d+))", [&guard](const httplib::Request& req, httplib::Response& res) {
        if (!guard.requireAdmin(req, res)) return;   // hanya admin
        int optId = std::stoi(req.matches[1]);
        OptionRepository optRepo;
        auto opt = optRepo.findById(optId);
        if (!opt) {
            res.status = 404;
            res.set_content("{\"error\":\"Opsi tidak ditemukan.\"}", "application/json");
            return;
        }

        // Cek sisa opsi untuk pertanyaan ini (minimal 2)
        auto allOpts = optRepo.findByQuestionId(opt->getQuestionId());
        if (allOpts.size() <= 2) {
            res.status = 400;
            res.set_content("{\"error\":\"Pertanyaan harus memiliki minimal 2 pilihan jawaban.\"}", "application/json");
            return;
        }

        if (optRepo.remove(optId)) {
            res.set_content("{\"message\":\"Pilihan jawaban berhasil dihapus.\"}", "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"Gagal menghapus opsi.\"}", "application/json");
        }
    });

    // -----------------------------------------------------------------
    // 5. ENDPOINT GAMEPLAY (AMAN DARI CHEAT - TIDAK MENGIRIM KUNCI JAWABAN)
    // -----------------------------------------------------------------
    // GET /api/play/:quizId -> Mengambil kuis & soal TANPA field is_correct
    svr.Get(R"(/api/play/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int quizId = std::stoi(req.matches[1]);
        QuizRepository quizRepo;
        auto quizOpt = quizRepo.findById(quizId);
        if (!quizOpt) {
            res.status = 404;
            res.set_content("{\"error\":\"Kuis tidak ditemukan.\"}", "application/json");
            return;
        }

        QuestionRepository qRepo;
        auto questions = qRepo.findByQuizId(quizId);

        nlohmann::json responseJson;
        responseJson["id"] = quizOpt->getId();
        responseJson["title"] = quizOpt->getTitle();
        responseJson["description"] = quizOpt->getDescription();

        nlohmann::json qArr = nlohmann::json::array();
        for (const auto& q : questions) {
            // ENKAPSULASI: includeAnswer = false agar is_correct TIDAK dikirim ke browser!
            qArr.push_back(q.toJson(false));
        }
        responseJson["questions"] = qArr;

        res.set_content(responseJson.dump(2), "application/json");
    });

    // -----------------------------------------------------------------
    // 5b. ENDPOINT PERMAINAN KLASIK (keadaan permainan dipegang server lewat RunEngine)
    // Pemilik permainan = hash token sesi login (tamu juga punya sesi).
    // -----------------------------------------------------------------
    auto runOwner = [&guard](const httplib::Request& req, httplib::Response& res, std::unique_ptr<User>& user) {
        user = guard.requireLogin(req, res);   // 401 bila belum masuk
        if (!user) return std::string();
        return AuthService::hashToken(AuthGuard::readCookie(req, AuthGuard::kCookieName));
    };

    // POST /api/runs -> mulai permainan. Body: {"quiz_id", "character_id", "count"}
    svr.Post("/api/runs", [runOwner](const httplib::Request& req, httplib::Response& res) {
        std::unique_ptr<User> user;
        std::string owner = runOwner(req, res, user);
        if (!user) return;
        try {
            nlohmann::json body = nlohmann::json::parse(req.body);
            std::mt19937 rng{std::random_device{}()};
            RunEngine engine;
            auto r = engine.start(owner, user->canSubmitToLeaderboard() ? user->getId() : 0, user->getName(),
                                  body.value("quiz_id", 0), body.value("character_id", 0), body.value("count", 0), rng);
            AuthGuard::sendJson(res, r.status, r.body);
        } catch (const std::exception&) {
            AuthGuard::sendError(res, 400, "Format request tidak valid.");
        }
    });

    // GET /api/runs/:id -> keadaan permainan + soal aktif (untuk lanjut setelah refresh)
    svr.Get(R"(/api/runs/(\d+))", [runOwner](const httplib::Request& req, httplib::Response& res) {
        std::unique_ptr<User> user;
        std::string owner = runOwner(req, res, user);
        if (!user) return;
        try {
            RunEngine engine;
            auto r = engine.state(owner, std::stoi(req.matches[1]));
            AuthGuard::sendJson(res, r.status, r.body);
        } catch (const std::exception&) {
            AuthGuard::sendError(res, 404, "Permainan tidak ditemukan.");
        }
    });

    // POST /api/runs/:id/answer -> jawab soal aktif. Body: {"position", "option_id"} (option_id kosong = waktu habis)
    svr.Post(R"(/api/runs/(\d+)/answer)", [runOwner](const httplib::Request& req, httplib::Response& res) {
        std::unique_ptr<User> user;
        std::string owner = runOwner(req, res, user);
        if (!user) return;
        try {
            nlohmann::json body = nlohmann::json::parse(req.body);
            int optionId = (body.contains("option_id") && body["option_id"].is_number_integer())
                               ? body["option_id"].get<int>() : 0;
            RunEngine engine;
            auto r = engine.answer(owner, std::stoi(req.matches[1]), body.value("position", 0), optionId);
            AuthGuard::sendJson(res, r.status, r.body);
        } catch (const std::exception&) {
            AuthGuard::sendError(res, 400, "Format request tidak valid.");
        }
    });

    // -----------------------------------------------------------------
    // 5c. ENDPOINT MODE SURVIVAL (SurvivalEngine). Hanya pemain yang sudah masuk (canPlaySurvival).
    // -----------------------------------------------------------------
    auto survivalOwner = [runOwner](const httplib::Request& req, httplib::Response& res, std::unique_ptr<User>& user) {
        std::string owner = runOwner(req, res, user);
        if (user && !user->canPlaySurvival()) {
            AuthGuard::sendError(res, 403, "Mode Survival hanya untuk pemain yang sudah masuk.");
            user.reset();
        }
        return owner;
    };

    // POST /api/survival -> mulai. Body: {"character_id"}
    svr.Post("/api/survival", [survivalOwner](const httplib::Request& req, httplib::Response& res) {
        std::unique_ptr<User> user;
        std::string owner = survivalOwner(req, res, user);
        if (!user) return;
        try {
            nlohmann::json body = nlohmann::json::parse(req.body);
            std::mt19937 rng{std::random_device{}()};
            SurvivalEngine engine;
            auto r = engine.start(owner, user->canSubmitToLeaderboard() ? user->getId() : 0, user->getName(),
                                  body.value("character_id", 0), rng);
            AuthGuard::sendJson(res, r.status, r.body);
        } catch (const std::exception&) {
            AuthGuard::sendError(res, 400, "Format request tidak valid.");
        }
    });

    // GET /api/survival/leaderboard -> Top 10 skor survival (harus didaftarkan sebelum rute :id)
    svr.Get("/api/survival/leaderboard", [](const httplib::Request&, httplib::Response& res) {
        SurvivalRepository repo;
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& s : repo.topScores(10))
            arr.push_back({{"player_name", s.playerName}, {"score", s.score}, {"rounds_cleared", s.roundsCleared}, {"frame", s.frame}});
        AuthGuard::sendJson(res, 200, arr);
    });

    // GET /api/survival/:id -> keadaan permainan (soal aktif, checkpoint, atau ringkasan)
    svr.Get(R"(/api/survival/(\d+))", [survivalOwner](const httplib::Request& req, httplib::Response& res) {
        std::unique_ptr<User> user;
        std::string owner = survivalOwner(req, res, user);
        if (!user) return;
        try {
            SurvivalEngine engine;
            auto r = engine.state(owner, std::stoi(req.matches[1]));
            AuthGuard::sendJson(res, r.status, r.body);
        } catch (const std::exception&) {
            AuthGuard::sendError(res, 404, "Permainan tidak ditemukan.");
        }
    });

    // POST /api/survival/:id/answer -> Body: {"position", "option_id"} (option_id kosong = waktu habis)
    svr.Post(R"(/api/survival/(\d+)/answer)", [survivalOwner](const httplib::Request& req, httplib::Response& res) {
        std::unique_ptr<User> user;
        std::string owner = survivalOwner(req, res, user);
        if (!user) return;
        try {
            nlohmann::json body = nlohmann::json::parse(req.body);
            int optionId = (body.contains("option_id") && body["option_id"].is_number_integer())
                               ? body["option_id"].get<int>() : 0;
            SurvivalEngine engine;
            auto r = engine.answer(owner, std::stoi(req.matches[1]), body.value("position", 0), optionId);
            AuthGuard::sendJson(res, r.status, r.body);
        } catch (const std::exception&) {
            AuthGuard::sendError(res, 400, "Format request tidak valid.");
        }
    });

    // POST /api/survival/:id/next -> lanjut ke ronde berikutnya (hanya dari checkpoint)
    svr.Post(R"(/api/survival/(\d+)/next)", [survivalOwner](const httplib::Request& req, httplib::Response& res) {
        std::unique_ptr<User> user;
        std::string owner = survivalOwner(req, res, user);
        if (!user) return;
        try {
            std::mt19937 rng{std::random_device{}()};
            SurvivalEngine engine;
            auto r = engine.next(owner, std::stoi(req.matches[1]), rng);
            AuthGuard::sendJson(res, r.status, r.body);
        } catch (const std::exception&) {
            AuthGuard::sendError(res, 404, "Permainan tidak ditemukan.");
        }
    });

    // POST /api/survival/:id/stop -> berhenti di checkpoint dan simpan skor
    svr.Post(R"(/api/survival/(\d+)/stop)", [survivalOwner](const httplib::Request& req, httplib::Response& res) {
        std::unique_ptr<User> user;
        std::string owner = survivalOwner(req, res, user);
        if (!user) return;
        try {
            SurvivalEngine engine;
            auto r = engine.stop(owner, std::stoi(req.matches[1]));
            AuthGuard::sendJson(res, r.status, r.body);
        } catch (const std::exception&) {
            AuthGuard::sendError(res, 404, "Permainan tidak ditemukan.");
        }
    });

    // GET /api/wallet -> jumlah koin pemain yang sedang masuk (tamu selalu 0)
    svr.Get("/api/wallet", [&guard](const httplib::Request& req, httplib::Response& res) {
        auto user = guard.requireLogin(req, res);
        if (!user) return;
        SurvivalRepository repo;
        int coins = user->canSubmitToLeaderboard() ? repo.coins(user->getId()) : 0;
        AuthGuard::sendJson(res, 200, nlohmann::json{{"coins", coins}});
    });

    // GET /api/profile -> koin, total poin, level, dan rank pemain yang sedang masuk (tamu: semua kosong)
    svr.Get("/api/profile", [&guard](const httplib::Request& req, httplib::Response& res) {
        auto user = guard.requireLogin(req, res);
        if (!user) return;
        SurvivalRepository repo;
        const bool real = user->canSubmitToLeaderboard();
        const LevelInfo lv = LevelRules::forPoints(real ? repo.totalPoints(user->getId()) : 0);
        AuthGuard::sendJson(res, 200, nlohmann::json{
            {"coins", real ? repo.coins(user->getId()) : 0},
            {"total_points", lv.totalPoints},
            {"level", lv.level},
            {"rank", lv.rank},
            {"frame", real ? ShopRepository().equipped(user->getId()) : std::string(ShopCatalog::defaultFor("frame"))},
            {"background", real ? ShopRepository().equipped(user->getId(), "background") : std::string(ShopCatalog::defaultFor("background"))},
            {"points_into_level", lv.pointsIntoLevel},
            {"points_for_next", lv.pointsForNext}
        });
    });

    // ---- Toko bingkai avatar. Tamu boleh melihat, tetapi hanya akun yang login yang bisa membeli/memasang.
    auto shopJson = [](int userId) {
        ShopRepository shop;
        const auto own = shop.owned(userId);
        const std::string eq = shop.equipped(userId, "frame");
        const std::string bg = shop.equipped(userId, "background");
        nlohmann::json items = nlohmann::json::array();
        for (const auto& it : ShopCatalog::items())
            items.push_back({{"id", it.id}, {"name", it.name}, {"description", it.description}, {"price", it.price}, {"kind", it.kind},
                             {"owned", own.count(it.id) > 0}, {"equipped", it.id == eq || it.id == bg}});
        return nlohmann::json{{"coins", SurvivalRepository().coins(userId)}, {"equipped", eq}, {"equipped_background", bg}, {"items", items}};
    };

    // GET /api/shop -> katalog + milik pemain + koin
    svr.Get("/api/shop", [&guard, shopJson](const httplib::Request& req, httplib::Response& res) {
        auto user = guard.requireLogin(req, res);
        if (!user) return;
        AuthGuard::sendJson(res, 200, shopJson(user->canSubmitToLeaderboard() ? user->getId() : 0));
    });

    // POST /api/shop/buy dan /api/shop/equip. Body: {"item_id"}. Balasan sukses = isi GET /api/shop yang baru.
    auto shopAction = [&guard, shopJson](bool buy) {
        return [&guard, shopJson, buy](const httplib::Request& req, httplib::Response& res) {
            auto user = guard.requireLogin(req, res);
            if (!user) return;
            if (!user->canSubmitToLeaderboard()) {
                AuthGuard::sendError(res, 403, "Toko hanya untuk pemain yang sudah masuk.");
                return;
            }
            std::string itemId;
            try { itemId = nlohmann::json::parse(req.body).value("item_id", ""); }
            catch (const std::exception&) { AuthGuard::sendError(res, 400, "Format request tidak valid."); return; }
            const ShopItem* item = ShopCatalog::find(itemId);
            if (!item) { AuthGuard::sendError(res, 404, "Barang tidak ditemukan."); return; }
            if (!buy && item->kind == "character") {
                AuthGuard::sendError(res, 400, "Karakter tidak perlu dipasang. Pilih saat memulai permainan.");
                return;
            }

            ShopRepository shop;
            if (buy) {
                switch (shop.buy(user->getId(), *item)) {
                    case BuyResult::Bought: break;
                    case BuyResult::AlreadyOwned: AuthGuard::sendError(res, 409, "Barang ini sudah kamu miliki."); return;
                    case BuyResult::NoCoins: AuthGuard::sendError(res, 402, "Koinmu belum cukup."); return;
                    case BuyResult::Error: AuthGuard::sendError(res, 500, "Gagal membeli barang."); return;
                }
            } else if (!shop.equip(user->getId(), item->id)) {
                AuthGuard::sendError(res, 403, "Barang ini belum kamu miliki.");
                return;
            }
            AuthGuard::sendJson(res, 200, shopJson(user->getId()));
        };
    };
    svr.Post("/api/shop/buy", shopAction(true));
    svr.Post("/api/shop/equip", shopAction(false));

    // -----------------------------------------------------------------
    // 6. ENDPOINT LEADERBOARD
    // -----------------------------------------------------------------
    // GET /api/leaderboard/:quizId -> Top 10 skor kuis
    svr.Get(R"(/api/leaderboard/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int quizId = std::stoi(req.matches[1]);
        SessionRepository repo;
        auto sessions = repo.findTop10ByQuizId(quizId);

        nlohmann::json arr = nlohmann::json::array();
        for (const auto& s : sessions) {
            arr.push_back(s.toJson());
        }
        res.set_content(arr.dump(2), "application/json");
    });
}

} // namespace QuizGame
