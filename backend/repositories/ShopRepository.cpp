#include "ShopRepository.h"
#include "../db.h"

using QuizGame::Database;

std::set<std::string> ShopRepository::owned(int userId) {
    auto stmt = Database::getInstance().prepare("SELECT item_id FROM user_items WHERE user_id = ?");
    stmt->bindInt(1, userId);
    std::set<std::string> out;
    for (const auto& r : stmt->executeQuery()) out.insert(r.at("item_id"));
    out.insert(ShopCatalog::defaultFor("frame"));
    out.insert(ShopCatalog::defaultFor("background"));
    return out;
}

std::string ShopRepository::equipped(int userId, const std::string& kind) {
    auto stmt = Database::getInstance().prepare(
        "SELECT item_id FROM user_items WHERE user_id = ? AND equipped = 1 AND item_id IN (" + ShopCatalog::sqlIdList(kind) + ") LIMIT 1");
    stmt->bindInt(1, userId);
    auto rows = stmt->executeQuery();
    return rows.empty() ? ShopCatalog::defaultFor(kind) : rows[0].at("item_id");
}

bool ShopRepository::canUseCharacter(int userId, const std::string& type) {
    const ShopItem* item = ShopCatalog::findCharacter(type);
    if (!item) return true;
    return userId > 0 && owned(userId).count(item->id) > 0;
}

BuyResult ShopRepository::buy(int userId, const ShopItem& item) {
    if (owned(userId).count(item.id)) return BuyResult::AlreadyOwned;

    // Klaim barangnya dulu: dari beberapa permintaan bersamaan, hanya satu yang berhasil menyisipkan baris.
    auto& db = Database::getInstance();
    auto add = db.prepare("INSERT IGNORE INTO user_items (user_id, item_id) VALUES (?, ?)");
    add->bindInt(1, userId);
    add->bindString(2, item.id);
    if (!add->execute()) return BuyResult::Error;
    if (add->getRowsAffected() == 0) return BuyResult::AlreadyOwned;

    auto pay = db.prepare("UPDATE wallets SET coins = coins - ? WHERE user_id = ? AND coins >= ?");
    pay->bindInt(1, item.price);
    pay->bindInt(2, userId);
    pay->bindInt(3, item.price);
    if (pay->execute() && pay->getRowsAffected() == 1) return BuyResult::Bought;

    auto undo = db.prepare("DELETE FROM user_items WHERE user_id = ? AND item_id = ?");   // koin kurang atau gagal: batalkan klaim
    undo->bindInt(1, userId);
    undo->bindString(2, item.id);
    undo->execute();
    return BuyResult::NoCoins;
}

bool ShopRepository::equip(int userId, const std::string& itemId) {
    const ShopItem* item = ShopCatalog::find(itemId);
    if (!item || item->kind == "character" || !owned(userId).count(itemId)) return false;
    auto stmt = Database::getInstance().prepare(   // hanya barang sejenis yang dilepas
        "UPDATE user_items SET equipped = (item_id = ?) WHERE user_id = ? AND item_id IN (" + ShopCatalog::sqlIdList(item->kind) + ")");
    stmt->bindString(1, itemId);
    stmt->bindInt(2, userId);
    return stmt->execute();
}
