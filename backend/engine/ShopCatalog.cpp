#include "ShopCatalog.h"

const std::vector<ShopItem>& ShopCatalog::items() {
    static const std::vector<ShopItem> kItems = {
        {"polos",    "Polos",           "Tanpa hiasan. Dimiliki semua pemain.",          0},
        {"kayu",     "Kayu Ek",         "Bingkai kayu cokelat tua.",                     100},
        {"perunggu", "Perunggu",        "Bingkai logam perunggu dengan sudut bertakik.", 200},
        {"perak",    "Perak",           "Bingkai perak dengan garis dalam tipis.",       400},
        {"zamrud",   "Zamrud",          "Bingkai hijau zamrud berlapis dua.",            700},
        {"mahkota",  "Mahkota Minerva", "Bingkai emas dengan mahkota di atasnya.",       1200},
        {"angel",    "Angel",           "Penyembuh (survival): pulih 8 HP tiap 3 jawaban benar, poin +5%.",   600, "character"},
        {"demon",    "Demon",           "Tangguh (survival): HP maksimal 125, poin +5%.",                   600, "character"},
        {"malam",    "Kota Malam",      "Latar bawaan. Dimiliki semua pemain.",                  0,   "background"}, 
        {"padang",   "Padang Pasir",    "Latar padang pasir dengan piramida dikejauhan.",               400, "background"},
        {"hutan_siang", "Hutan Siang",  "Latar hutan dengan reruntuhan, air terjun, dan kastil di siang hari.", 400, "background"},
        {"hutan_malam", "Hutan Malam",  "Latar hutan yang sama di bawah bulan dan bintang.",     400, "background"},
    };
    return kItems;
}

const ShopItem* ShopCatalog::find(const std::string& id) {
    for (const auto& it : items())
        if (it.id == id) return &it;
    return nullptr;
}

const char* ShopCatalog::defaultFor(const std::string& kind) {
    if (kind == "frame") return "polos";
    if (kind == "background") return "malam";
    return "";
}

const ShopItem* ShopCatalog::findCharacter(const std::string& type) {
    const ShopItem* it = find(type);
    return (it && it->kind == "character") ? it : nullptr;
}

std::string ShopCatalog::sqlIdList(const std::string& kind) {
    std::string out;
    for (const auto& it : items())
        if (it.kind == kind) out += (out.empty() ? "'" : ",'") + it.id + "'";
    return out.empty() ? "''" : out;
}
