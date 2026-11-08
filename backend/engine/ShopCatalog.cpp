#include "ShopCatalog.h"

const std::vector<ShopItem>& ShopCatalog::items() {
    static const std::vector<ShopItem> kItems = {
        {"polos",    "Polos",           "Tanpa hiasan. Dimiliki semua pemain.",          0},
        {"kayu",     "Kayu Ek",         "Bingkai kayu cokelat tua.",                     100},
        {"perunggu", "Perunggu",        "Bingkai logam perunggu dengan sudut bertakik.", 200},
        {"perak",    "Perak",           "Bingkai perak dengan garis dalam tipis.",       400},
        {"zamrud",   "Zamrud",          "Bingkai hijau zamrud berlapis dua.",            700},
        {"mahkota",  "Mahkota Minerva", "Bingkai emas dengan mahkota di atasnya.",       1200},
    };
    return kItems;
}

const ShopItem* ShopCatalog::find(const std::string& id) {
    for (const auto& it : items())
        if (it.id == id) return &it;
    return nullptr;
}