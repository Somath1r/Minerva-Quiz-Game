#pragma once
#ifndef SHOP_CATALOG_H
#define SHOP_CATALOG_H

#include <string>
#include <vector>

// Daftar barang toko. Tiga jenis (kind):
//  - "frame"      bingkai avatar (kosmetik). Bawaan gratis: "polos".
//  - "background" latar arena permainan (kosmetik). Bawaan gratis: "malam".
//  - "character"  karakter yang bisa dimainkan. id = tipe karakter (angel, demon). Wajib dibeli sebelum dipakai.
// Barang bawaan dimiliki semua pemain; barang lain dibeli dengan koin.
struct ShopItem {
    std::string id;
    std::string name;
    std::string description;
    int price;
    std::string kind = "frame";
};

class ShopCatalog {
public:
    static const std::vector<ShopItem>& items();
    static const ShopItem* find(const std::string& id);   // nullptr bila tidak ada
    static const char* defaultId() { return "polos"; }   // bingkai bawaan
    static const char* defaultFor(const std::string& kind);   // "polos" (frame), "malam" (background), "" (character)
    static const ShopItem* findCharacter(const std::string& type);   // nullptr = karakter gratis
    static std::string sqlIdList(const std::string& kind);   // contoh: 'kayu','perak' (id dari konstanta, aman untuk SQL)
};

#endif // SHOP_CATALOG_H
