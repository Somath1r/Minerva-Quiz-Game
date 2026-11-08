#pragma once
#ifndef SHOP_CATALOG_H
#define SHOP_CATALOG_H

#include <string>
#include <vector>

// Daftar barang toko. Semua barang berupa bingkai avatar (kosmetik, tidak memengaruhi permainan).
// "polos" gratis dan dimiliki semua pemain; bingkai lain dibeli dengan koin.
struct ShopItem {
    std::string id;
    std::string name;
    std::string description;
    int price;
};

class ShopCatalog {
public:
    static const std::vector<ShopItem>& items();
    static const ShopItem* find(const std::string& id);   // nullptr bila tidak ada
    static const char* defaultId() { return "polos"; }
};

#endif // SHOP_CATALOG_H