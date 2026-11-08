#pragma once
#ifndef SHOP_REPOSITORY_H
#define SHOP_REPOSITORY_H

#include <set>
#include <string>
#include "../engine/ShopCatalog.h"

// Barang milik pemain (user_items) dan pembelian memakai koin (wallets).
enum class BuyResult { Bought, AlreadyOwned, NoCoins, Error };

class ShopRepository {
public:
    std::set<std::string> owned(int userId);
    std::string equipped(int userId);   // id bingkai terpasang; "polos" bila tidak ada
    // Klaim barang lalu kurangi koin. Tidak pernah memotong koin dua kali untuk barang yang sama.
    BuyResult buy(int userId, const ShopItem& item);
    // Pasang barang yang dimiliki. "polos" melepas bingkai. Return false bila belum dimiliki atau gagal.
    bool equip(int userId, const std::string& itemId);
};

#endif // SHOP_REPOSITORY_H