#include "SurvivalRepository.h"
#include "../engine/ShopCatalog.h"

using QuizGame::Database;

namespace {
bool insertQuestions(int runId, int round, const std::vector<int>& ids) {
    for (size_t i = 0; i < ids.size(); ++i) {
        auto q = Database::getInstance().prepare(
            "INSERT INTO survival_questions (run_id, round_no, pos, question_id) VALUES (?, ?, ?, ?)");
        q->bindInt(1, runId);
        q->bindInt(2, round);
        q->bindInt(3, static_cast<int>(i));
        q->bindInt(4, ids[i]);
        if (!q->execute()) return false;
    }
    return true;
}
}

bool SurvivalRepository::create(SurvivalRow& run, const std::vector<int>& firstRoundIds) {
    auto ins = Database::getInstance().prepare(
        "INSERT INTO survival_runs (owner_hash, user_id, player_name, character_id, max_hp, hp, round_no, pos, "
        "pouch, banked, rounds_cleared, correct_total, status, started_ms) "
        "VALUES (?, ?, ?, ?, ?, ?, 1, 0, 0, 0, 0, 0, 'active', ?)");
    ins->bindString(1, run.ownerHash);
    run.userId > 0 ? ins->bindInt(2, run.userId) : ins->bindNull(2);
    ins->bindString(3, run.playerName);
    ins->bindInt(4, run.characterId);
    ins->bindInt(5, run.maxHp);
    ins->bindInt(6, run.hp);
    ins->bindString(7, std::to_string(run.startedMs));
    if (!ins->execute()) return false;
    run.id = ins->getLastInsertId();

    if (!insertQuestions(run.id, 1, firstRoundIds)) {
        auto del = Database::getInstance().prepare("DELETE FROM survival_runs WHERE id = ?");
        del->bindInt(1, run.id);
        del->execute();
        run.id = 0;
        return false;
    }
    return true;
}

std::optional<SurvivalRow> SurvivalRepository::find(int id) {
    auto stmt = Database::getInstance().prepare(
        "SELECT id, owner_hash, user_id, player_name, character_id, max_hp, hp, round_no, pos, pouch, banked, "
        "rounds_cleared, correct_total, status, end_reason, started_ms FROM survival_runs WHERE id = ?");
    stmt->bindInt(1, id);
    auto rows = stmt->executeQuery();
    if (rows.empty()) return std::nullopt;
    const auto& r = rows[0];
    SurvivalRow run;
    run.id = std::stoi(r.at("id"));
    run.ownerHash = r.at("owner_hash");
    run.userId = r.at("user_id").empty() ? 0 : std::stoi(r.at("user_id"));
    run.playerName = r.at("player_name");
    run.characterId = std::stoi(r.at("character_id"));
    run.maxHp = std::stoi(r.at("max_hp"));
    run.hp = std::stoi(r.at("hp"));
    run.round = std::stoi(r.at("round_no"));
    run.pos = std::stoi(r.at("pos"));
    run.pouch = std::stoi(r.at("pouch"));
    run.banked = std::stoi(r.at("banked"));
    run.roundsCleared = std::stoi(r.at("rounds_cleared"));
    run.correctTotal = std::stoi(r.at("correct_total"));
    run.status = r.at("status");
    run.endReason = r.at("end_reason");
    run.startedMs = std::stoll(r.at("started_ms"));
    return run;
}

std::vector<int> SurvivalRepository::questionIds(int runId, int round) {
    auto stmt = Database::getInstance().prepare(
        "SELECT question_id FROM survival_questions WHERE run_id = ? AND round_no = ? ORDER BY pos ASC");
    stmt->bindInt(1, runId);
    stmt->bindInt(2, round);
    std::vector<int> ids;
    for (const auto& r : stmt->executeQuery()) ids.push_back(std::stoi(r.at("question_id")));
    return ids;
}

std::set<int> SurvivalRepository::usedQuestionIds(int runId) {
    auto stmt = Database::getInstance().prepare("SELECT question_id FROM survival_questions WHERE run_id = ?");
    stmt->bindInt(1, runId);
    std::set<int> ids;
    for (const auto& r : stmt->executeQuery()) ids.insert(std::stoi(r.at("question_id")));
    return ids;
}

bool SurvivalRepository::addRound(int runId, int round, const std::vector<int>& ids) {
    return insertQuestions(runId, round, ids);
}

bool SurvivalRepository::saveProgress(const SurvivalRow& run) {
    auto stmt = Database::getInstance().prepare(
        "UPDATE survival_runs SET hp = ?, round_no = ?, pos = ?, pouch = ?, banked = ?, rounds_cleared = ?, "
        "correct_total = ?, status = ?, end_reason = ?, started_ms = ? WHERE id = ?");
    stmt->bindInt(1, run.hp);
    stmt->bindInt(2, run.round);
    stmt->bindInt(3, run.pos);
    stmt->bindInt(4, run.pouch);
    stmt->bindInt(5, run.banked);
    stmt->bindInt(6, run.roundsCleared);
    stmt->bindInt(7, run.correctTotal);
    stmt->bindString(8, run.status);
    stmt->bindString(9, run.endReason);
    stmt->bindString(10, std::to_string(run.startedMs));
    stmt->bindInt(11, run.id);
    return stmt->execute();
}

bool SurvivalRepository::saveAnswer(int runId, int round, int pos, int optionId, bool correct) {
    auto stmt = Database::getInstance().prepare(
        "UPDATE survival_questions SET answered = 1, option_id = ?, is_correct = ? "
        "WHERE run_id = ? AND round_no = ? AND pos = ?");
    optionId > 0 ? stmt->bindInt(1, optionId) : stmt->bindNull(1);
    stmt->bindBool(2, correct);
    stmt->bindInt(3, runId);
    stmt->bindInt(4, round);
    stmt->bindInt(5, pos);
    return stmt->execute();
}

int SurvivalRepository::wrongInRound(int runId, int round) {
    auto stmt = Database::getInstance().prepare(
        "SELECT COUNT(*) AS c FROM survival_questions WHERE run_id = ? AND round_no = ? AND answered = 1 AND is_correct = 0");
    stmt->bindInt(1, runId);
    stmt->bindInt(2, round);
    auto rows = stmt->executeQuery();
    return rows.empty() ? 0 : std::stoi(rows[0].at("c"));
}

bool SurvivalRepository::saveScore(int userId, const std::string& playerName, int score, int roundsCleared) {
    auto stmt = Database::getInstance().prepare(
        "INSERT INTO survival_scores (user_id, player_name, score, rounds_cleared) VALUES (?, ?, ?, ?)");
    stmt->bindInt(1, userId);
    stmt->bindString(2, playerName);
    stmt->bindInt(3, score);
    stmt->bindInt(4, roundsCleared);
    return stmt->execute();
}

std::vector<SurvivalScoreRow> SurvivalRepository::topScores(int limit) {
    auto stmt = Database::getInstance().prepare(
        "SELECT s.player_name, s.score, s.rounds_cleared, COALESCE(ui.item_id, 'polos') AS frame "
        "FROM survival_scores s LEFT JOIN user_items ui ON ui.user_id = s.user_id AND ui.equipped = 1 AND ui.item_id IN (" + ShopCatalog::sqlIdList("frame") + ") "
        "ORDER BY s.score DESC, s.rounds_cleared DESC, s.id ASC LIMIT ?");
    stmt->bindInt(1, limit);
    std::vector<SurvivalScoreRow> out;
    for (const auto& r : stmt->executeQuery())
        out.push_back({r.at("player_name"), std::stoi(r.at("score")), std::stoi(r.at("rounds_cleared")), r.at("frame")});
    return out;
}

int SurvivalRepository::recentCount(const std::string& ownerHash) {
    auto stmt = Database::getInstance().prepare(
        "SELECT COUNT(*) AS c FROM survival_runs WHERE owner_hash = ? AND created_at > NOW() - INTERVAL 10 MINUTE");
    stmt->bindString(1, ownerHash);
    auto rows = stmt->executeQuery();
    return rows.empty() ? 0 : std::stoi(rows[0].at("c"));
}

bool SurvivalRepository::addCoins(int userId, int amount) {
    auto stmt = Database::getInstance().prepare(
        "INSERT INTO wallets (user_id, coins) VALUES (?, ?) ON DUPLICATE KEY UPDATE coins = coins + ?");
    stmt->bindInt(1, userId);
    stmt->bindInt(2, amount);
    stmt->bindInt(3, amount);
    return stmt->execute();
}

long long SurvivalRepository::totalPoints(int userId) {
    auto stmt = Database::getInstance().prepare(
        "SELECT GREATEST(0, "
        "(SELECT COALESCE(SUM(score), 0) FROM game_sessions WHERE user_id = ?) + "
        "(SELECT COALESCE(SUM(score), 0) FROM survival_scores WHERE user_id = ?) + "
        "(SELECT COALESCE(SUM(points), 0) FROM point_bonus WHERE user_id = ?)) AS total");
    stmt->bindInt(1, userId);
    stmt->bindInt(2, userId);
    stmt->bindInt(3, userId);
    auto rows = stmt->executeQuery();
    return rows.empty() ? 0 : std::stoll(rows[0].at("total"));
}

bool SurvivalRepository::grant(int userId, int coinsDelta, int pointsDelta) {
    auto& db = Database::getInstance();
    if (coinsDelta != 0) {
        auto stmt = db.prepare(
            "INSERT INTO wallets (user_id, coins) VALUES (?, GREATEST(0, ?)) "
            "ON DUPLICATE KEY UPDATE coins = LEAST(2000000000, GREATEST(0, coins + ?))");
        stmt->bindInt(1, userId);
        stmt->bindInt(2, coinsDelta);
        stmt->bindInt(3, coinsDelta);
        if (!stmt->execute()) return false;
    }
    if (pointsDelta != 0) {
        auto stmt = db.prepare(
            "INSERT INTO point_bonus (user_id, points) VALUES (?, ?) "
            "ON DUPLICATE KEY UPDATE points = points + ?");
        stmt->bindInt(1, userId);
        stmt->bindInt(2, pointsDelta);
        stmt->bindInt(3, pointsDelta);
        if (!stmt->execute()) return false;
    }
    return true;
}

int SurvivalRepository::coins(int userId) {
    auto stmt = Database::getInstance().prepare("SELECT coins FROM wallets WHERE user_id = ?");
    stmt->bindInt(1, userId);
    auto rows = stmt->executeQuery();
    return rows.empty() ? 0 : std::stoi(rows[0].at("coins"));
}
