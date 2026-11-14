#include "AuthSchema.h"
#include "../db.h"
#include <iostream>

bool AuthSchema::ensure() {
    auto& db = QuizGame::Database::getInstance();
    if (db.isUsingFallback()) return false;   // login butuh MySQL sungguhan

    const char* statements[] = {
        "CREATE TABLE IF NOT EXISTS users ("
        "  id INT AUTO_INCREMENT PRIMARY KEY,"
        "  username VARCHAR(20) NOT NULL,"
        "  password_hash VARCHAR(255) NOT NULL,"
        "  role ENUM('admin','player') NOT NULL DEFAULT 'player',"
        "  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "  UNIQUE KEY uq_users_username (username)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS auth_sessions ("
        "  id INT AUTO_INCREMENT PRIMARY KEY,"
        "  token_hash CHAR(64) NOT NULL,"
        "  user_id INT NULL,"
        "  guest_name VARCHAR(80) NULL,"
        "  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "  expires_at DATETIME NOT NULL,"
        "  UNIQUE KEY uq_auth_token (token_hash),"
        "  KEY idx_auth_expires (expires_at)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS role_audit ("
        "  id INT AUTO_INCREMENT PRIMARY KEY,"
        "  actor_id INT NOT NULL,"
        "  target_id INT NOT NULL,"
        "  old_role VARCHAR(10) NOT NULL,"
        "  new_role VARCHAR(10) NOT NULL,"
        "  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        // Permainan klasik yang sedang berjalan (keadaan disimpan di server)
        "CREATE TABLE IF NOT EXISTS game_runs ("
        "  id INT AUTO_INCREMENT PRIMARY KEY,"
        "  owner_hash CHAR(64) NOT NULL,"
        "  user_id INT NULL,"
        "  player_name VARCHAR(100) NOT NULL,"
        "  quiz_id INT NOT NULL,"
        "  character_id INT NOT NULL,"
        "  total INT NOT NULL,"
        "  hp INT NOT NULL,"
        "  damage_per_wrong INT NOT NULL,"
        "  correct_count INT NOT NULL DEFAULT 0,"
        "  pos INT NOT NULL DEFAULT 0,"
        "  status ENUM('active','won','lost') NOT NULL DEFAULT 'active',"
        "  started_ms BIGINT NOT NULL DEFAULT 0,"
        "  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "  KEY idx_runs_owner (owner_hash),"
        "  CONSTRAINT fk_runs_quiz FOREIGN KEY (quiz_id) REFERENCES quizzes (id) ON DELETE CASCADE"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS run_questions ("
        "  run_id INT NOT NULL,"
        "  pos INT NOT NULL,"
        "  question_id INT NOT NULL,"
        "  answered TINYINT(1) NOT NULL DEFAULT 0,"
        "  option_id INT NULL,"
        "  is_correct TINYINT(1) NULL,"
        "  PRIMARY KEY (run_id, pos),"
        "  CONSTRAINT fk_rq_run FOREIGN KEY (run_id) REFERENCES game_runs (id) ON DELETE CASCADE"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        // Mode survival: permainan berjalan, soal tiap ronde, skor, dan dompet koin
        "CREATE TABLE IF NOT EXISTS survival_runs ("
        "  id INT AUTO_INCREMENT PRIMARY KEY,"
        "  owner_hash CHAR(64) NOT NULL,"
        "  user_id INT NULL,"
        "  player_name VARCHAR(100) NOT NULL,"
        "  character_id INT NOT NULL,"
        "  max_hp INT NOT NULL,"
        "  hp INT NOT NULL,"
        "  round_no INT NOT NULL DEFAULT 1,"
        "  pos INT NOT NULL DEFAULT 0,"
        "  pouch INT NOT NULL DEFAULT 0,"
        "  banked INT NOT NULL DEFAULT 0,"
        "  rounds_cleared INT NOT NULL DEFAULT 0,"
        "  correct_total INT NOT NULL DEFAULT 0,"
        "  status ENUM('active','checkpoint','over') NOT NULL DEFAULT 'active',"
        "  end_reason VARCHAR(10) NOT NULL DEFAULT '',"
        "  started_ms BIGINT NOT NULL DEFAULT 0,"
        "  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "  KEY idx_sruns_owner (owner_hash)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS survival_questions ("
        "  run_id INT NOT NULL,"
        "  round_no INT NOT NULL,"
        "  pos INT NOT NULL,"
        "  question_id INT NOT NULL,"
        "  answered TINYINT(1) NOT NULL DEFAULT 0,"
        "  option_id INT NULL,"
        "  is_correct TINYINT(1) NULL,"
        "  PRIMARY KEY (run_id, round_no, pos),"
        "  CONSTRAINT fk_sq_run FOREIGN KEY (run_id) REFERENCES survival_runs (id) ON DELETE CASCADE"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS survival_scores ("
        "  id INT AUTO_INCREMENT PRIMARY KEY,"
        "  user_id INT NOT NULL,"
        "  player_name VARCHAR(100) NOT NULL,"
        "  score INT NOT NULL,"
        "  rounds_cleared INT NOT NULL,"
        "  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "  KEY idx_sscore_score (score),"
        "  CONSTRAINT fk_sscore_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS wallets ("
        "  user_id INT NOT NULL PRIMARY KEY,"
        "  coins INT NOT NULL DEFAULT 0,"
        "  CONSTRAINT fk_wallet_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        "CREATE TABLE IF NOT EXISTS user_items ("
        "  user_id INT NOT NULL,"
        "  item_id VARCHAR(20) NOT NULL,"
        "  equipped TINYINT(1) NOT NULL DEFAULT 0,"
        "  PRIMARY KEY (user_id, item_id),"
        "  CONSTRAINT fk_items_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",

        // Poin tambahan dari admin (untuk uji coba). Dijumlahkan ke total poin pemain.
        "CREATE TABLE IF NOT EXISTS point_bonus ("
        "  user_id INT NOT NULL PRIMARY KEY,"
        "  points BIGINT NOT NULL DEFAULT 0,"
        "  CONSTRAINT fk_bonus_user FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4"
    };
    for (const char* sql : statements) {
        if (!db.executeRaw(sql)) {
            std::cerr << "[Auth] Gagal membuat tabel login. Pastikan user MySQL punya izin CREATE." << std::endl;
            return false;
        }
    }

    // Karakter toko (Angel, Demon). Idempoten: hanya disisipkan bila tipenya belum ada. Gagal tidak menghentikan server.
    for (const char* sql : {
        "INSERT INTO characters (name, type, sprite_idle, sprite_hit, sprite_win) SELECT 'Angel Seraphine', 'angel', "
        "'assets/characters/angel_idle.png', 'assets/characters/angel_hit.png', 'assets/characters/angel_win.png' "
        "FROM DUAL WHERE NOT EXISTS (SELECT 1 FROM characters WHERE type = 'angel')",
        "INSERT INTO characters (name, type, sprite_idle, sprite_hit, sprite_win) SELECT 'Demon Malphas', 'demon', "
        "'assets/characters/demon_idle.png', 'assets/characters/demon_hit.png', 'assets/characters/demon_win.png' "
        "FROM DUAL WHERE NOT EXISTS (SELECT 1 FROM characters WHERE type = 'demon')"}) {
        if (!db.executeRaw(sql)) std::cerr << "[Schema] Gagal menyisipkan karakter toko (tabel characters ada?)." << std::endl;
    }

    // Kolom user_id di game_sessions (NULL = skor tamu). Dicek dulu agar kompatibel
    // dengan MySQL dan MariaDB (MySQL tidak mengenal "ADD COLUMN IF NOT EXISTS").
    auto check = db.prepare(
        "SELECT COUNT(*) AS c FROM information_schema.columns "
        "WHERE table_schema = DATABASE() AND table_name = 'game_sessions' AND column_name = 'user_id'");
    auto rows = check->executeQuery();
    bool hasColumn = !rows.empty() && rows[0].count("c") && rows[0].at("c") != "0";
    if (!hasColumn) {
        if (!db.executeRaw("ALTER TABLE game_sessions ADD COLUMN user_id INT NULL, ADD INDEX idx_gs_user (user_id)")) {
            std::cerr << "[Auth] Gagal menambah kolom game_sessions.user_id" << std::endl;
            return false;
        }
        std::cout << "[Auth] Kolom game_sessions.user_id ditambahkan." << std::endl;
    }

    // Kolom questions.difficulty (easy | normal | hard). Soal lama otomatis "normal".
    auto chk2 = db.prepare(
        "SELECT COUNT(*) AS c FROM information_schema.columns "
        "WHERE table_schema = DATABASE() AND table_name = 'questions' AND column_name = 'difficulty'");
    auto rows2 = chk2->executeQuery();
    bool hasDiff = !rows2.empty() && rows2[0].count("c") && rows2[0].at("c") != "0";
    if (!hasDiff) {
        if (!db.executeRaw("ALTER TABLE questions ADD COLUMN difficulty ENUM('easy','normal','hard') NOT NULL DEFAULT 'normal'")) {
            std::cerr << "[Schema] Gagal menambah kolom questions.difficulty" << std::endl;
            return false;
        }
        std::cout << "[Schema] Kolom questions.difficulty ditambahkan." << std::endl;
    }

    // Kolom questions.image_url: path gambar soal hasil unggahan admin (NULL = tanpa gambar).
    auto chk3 = db.prepare(
        "SELECT COUNT(*) AS c FROM information_schema.columns "
        "WHERE table_schema = DATABASE() AND table_name = 'questions' AND column_name = 'image_url'");
    auto rows3 = chk3->executeQuery();
    bool hasImage = !rows3.empty() && rows3[0].count("c") && rows3[0].at("c") != "0";
    if (!hasImage) {
        if (!db.executeRaw("ALTER TABLE questions ADD COLUMN image_url VARCHAR(80) NULL")) {
            std::cerr << "[Schema] Gagal menambah kolom questions.image_url" << std::endl;
            return false;
        }
        std::cout << "[Schema] Kolom questions.image_url ditambahkan." << std::endl;
    }
    return true;
}
