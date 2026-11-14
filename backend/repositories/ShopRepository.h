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
    // id barang terpasang untuk satu jenis ("frame" atau "background"); barang bawaan bila tidak ada
    std::string equipped(int userId, const std::string& kind = "frame");
    // true bila karakter gratis, atau pemain (userId > 0) sudah membelinya. Tamu (0) tidak bisa memakai karakter toko.
    bool canUseCharacter(int userId, const std::string& type);
    // Kurangi koin lalu catat kepemilikan. Tidak pernah memotong koin dua kali untuk barang yang sama.
    BuyResult buy(int userId, const ShopItem& item);
    // Pasang barang yang dimiliki, hanya melepas barang sejenis. Barang bawaan melepas yang lain. Karakter tidak bisa dipasang. Return false bila belum dimiliki atau gagal.
    bool equip(int userId, const std::string& itemId);
};

#endif // SHOP_REPOSITORY_H
