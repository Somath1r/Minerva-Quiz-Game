#include "RunRepository.h"

using QuizGame::Database;

bool RunRepository::create(RunRow& run, const std::vector<int>& questionIds) {
    auto ins = Database::getInstance().prepare(
        "INSERT INTO game_runs (owner_hash, user_id, player_name, quiz_id, character_id, total, hp, "
        "damage_per_wrong, correct_count, pos, status, started_ms) VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0, 0, 'active', ?)");
    ins->bindString(1, run.ownerHash);
    run.userId > 0 ? ins->bindInt(2, run.userId) : ins->bindNull(2);
    ins->bindString(3, run.playerName);
    ins->bindInt(4, run.quizId);
    ins->bindInt(5, run.characterId);
    ins->bindInt(6, run.total);
    ins->bindInt(7, run.hp);
    ins->bindInt(8, run.damagePerWrong);
    ins->bindString(9, std::to_string(run.startedMs));
    if (!ins->execute()) return false;
    run.id = ins->getLastInsertId();

    for (size_t i = 0; i < questionIds.size(); ++i) {
        auto q = Database::getInstance().prepare(
            "INSERT INTO run_questions (run_id, pos, question_id) VALUES (?, ?, ?)");
        q->bindInt(1, run.id);
        q->bindInt(2, static_cast<int>(i));
        q->bindInt(3, questionIds[i]);
        if (!q->execute()) {
            auto del = Database::getInstance().prepare("DELETE FROM game_runs WHERE id = ?");
            del->bindInt(1, run.id);
            del->execute();
            run.id = 0;
            return false;
        }
    }
    return true;
}

int RunRepository::recentCount(const std::string& ownerHash) {
    auto stmt = Database::getInstance().prepare(
        "SELECT COUNT(*) AS c FROM game_runs WHERE owner_hash = ? AND created_at > NOW() - INTERVAL 10 MINUTE");
    stmt->bindString(1, ownerHash);
    auto rows = stmt->executeQuery();
    return rows.empty() ? 0 : std::stoi(rows[0].at("c"));
}

std::optional<RunRow> RunRepository::find(int id) {
    auto stmt = Database::getInstance().prepare(
        "SELECT id, owner_hash, user_id, player_name, quiz_id, character_id, total, hp, damage_per_wrong, "
        "correct_count, pos, status, started_ms FROM game_runs WHERE id = ?");
    stmt->bindInt(1, id);
    auto rows = stmt->executeQuery();
    if (rows.empty()) return std::nullopt;
    const auto& r = rows[0];
    RunRow run;
    run.id = std::stoi(r.at("id"));
    run.ownerHash = r.at("owner_hash");
    run.userId = r.at("user_id").empty() ? 0 : std::stoi(r.at("user_id"));
    run.playerName = r.at("player_name");
    run.quizId = std::stoi(r.at("quiz_id"));
    run.characterId = std::stoi(r.at("character_id"));
    run.total = std::stoi(r.at("total"));
    run.hp = std::stoi(r.at("hp"));
    run.damagePerWrong = std::stoi(r.at("damage_per_wrong"));
    run.correct = std::stoi(r.at("correct_count"));
    run.pos = std::stoi(r.at("pos"));
    run.status = r.at("status");
    run.startedMs = std::stoll(r.at("started_ms"));
    return run;
}

std::vector<int> RunRepository::questionIds(int runId) {
    auto stmt = Database::getInstance().prepare(
        "SELECT question_id FROM run_questions WHERE run_id = ? ORDER BY pos ASC");
    stmt->bindInt(1, runId);
    std::vector<int> ids;
    for (const auto& r : stmt->executeQuery()) ids.push_back(std::stoi(r.at("question_id")));
    return ids;
}

bool RunRepository::saveProgress(const RunRow& run) {
    auto stmt = Database::getInstance().prepare(
        "UPDATE game_runs SET hp = ?, correct_count = ?, pos = ?, status = ?, started_ms = ? WHERE id = ?");
    stmt->bindInt(1, run.hp);
    stmt->bindInt(2, run.correct);
    stmt->bindInt(3, run.pos);
    stmt->bindString(4, run.status);
    stmt->bindString(5, std::to_string(run.startedMs));
    stmt->bindInt(6, run.id);
    return stmt->execute();
}

bool RunRepository::saveAnswer(int runId, int pos, int optionId, bool correct) {
    auto stmt = Database::getInstance().prepare(
        "UPDATE run_questions SET answered = 1, option_id = ?, is_correct = ? WHERE run_id = ? AND pos = ?");
    optionId > 0 ? stmt->bindInt(1, optionId) : stmt->bindNull(1);
    stmt->bindBool(2, correct);
    stmt->bindInt(3, runId);
    stmt->bindInt(4, pos);
    return stmt->execute();
}

std::vector<RunAnswerRow> RunRepository::answers(int runId) {
    auto stmt = Database::getInstance().prepare(
        "SELECT pos, question_id, option_id, is_correct, answered FROM run_questions WHERE run_id = ? ORDER BY pos ASC");
    stmt->bindInt(1, runId);
    std::vector<RunAnswerRow> out;
    for (const auto& r : stmt->executeQuery()) {
        RunAnswerRow a;
        a.pos = std::stoi(r.at("pos"));
        a.questionId = std::stoi(r.at("question_id"));
        a.optionId = r.at("option_id").empty() ? 0 : std::stoi(r.at("option_id"));
        a.correct = r.at("is_correct") == "1";
        a.answered = r.at("answered") == "1";
        out.push_back(a);
    }
    return out;
}