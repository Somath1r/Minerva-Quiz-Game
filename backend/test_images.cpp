#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <string>
#include "models/Question.h"
#include "services/ImageStore.h"

// Tes penyimpanan gambar soal dan validasi path (tanpa database, tanpa assert).
static int g_failed = 0;
static int g_passed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) { ++g_passed; }                                                \
        else { ++g_failed; std::cerr << "  [GAGAL] " #cond "  (baris " << __LINE__ << ")" << std::endl; } \
    } while (0)

namespace fs = std::filesystem;

static const std::string PNG("\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16);
static const std::string JPG("\xff\xd8\xff\xe0\0\x10JFIF", 10);
static const std::string GIF("GIF89a\x01\0\x01\0", 11);
static const std::string WEBP("RIFF\x24\0\0\0WEBPVP8 ", 16);

static void testDetect() {
    std::cout << "[TEST] 1. Jenis gambar dari isi file..." << std::endl;
    CHECK(ImageStore::detectExtension(PNG) == "png");
    CHECK(ImageStore::detectExtension(JPG) == "jpg");
    CHECK(ImageStore::detectExtension(std::string("\xff\xd8\x00\x00", 4)).empty());   // dua byte awal JPEG saja tidak cukup
    CHECK(ImageStore::detectExtension(GIF) == "gif");
    CHECK(ImageStore::detectExtension(std::string("GIF87a....", 10)) == "gif");
    CHECK(ImageStore::detectExtension(WEBP) == "webp");
    CHECK(ImageStore::detectExtension("").empty());
    CHECK(ImageStore::detectExtension("<svg xmlns='http://www.w3.org/2000/svg'><script>alert(1)</script></svg>").empty());
    CHECK(ImageStore::detectExtension("<html><script>alert(1)</script></html>").empty());
    CHECK(ImageStore::detectExtension(std::string("MZ\x90\0\x03\0\0\0 program", 16)).empty());
    CHECK(ImageStore::detectExtension(std::string("RIFF\x24\0\0\0WAVEfmt ", 16)).empty());   // RIFF tetapi bukan WebP
    CHECK(ImageStore::detectExtension(std::string("\x89PNG\r\n\x1a", 7)).empty());      // PNG terpotong (7 dari 8 byte)
    CHECK(ImageStore::detectExtension("RIFF").empty());
}

static void testPath() {
    std::cout << "[TEST] 2. Path gambar yang sah..." << std::endl;
    const std::string h = "0123456789abcdef0123456789abcdef";
    for (const char* e : {"png", "jpg", "webp", "gif"}) CHECK(ImageStore::isValidPath("uploads/" + h + "." + e));
    CHECK(!ImageStore::isValidPath(""));
    CHECK(!ImageStore::isValidPath("uploads/" + h + ".svg"));
    CHECK(!ImageStore::isValidPath("uploads/" + h + ".PNG"));
    CHECK(!ImageStore::isValidPath("uploads/../" + h + ".png"));
    CHECK(!ImageStore::isValidPath("../uploads/" + h + ".png"));
    CHECK(!ImageStore::isValidPath("uploads/" + h.substr(1) + ".png"));          // 31 hex
    CHECK(!ImageStore::isValidPath("uploads/" + h + "0.png"));                   // 33 hex
    CHECK(!ImageStore::isValidPath("uploads/" + std::string(32, 'G') + ".png"));
    CHECK(!ImageStore::isValidPath("/uploads/" + h + ".png"));
    CHECK(!ImageStore::isValidPath("http://evil.example/" + h + ".png"));
    CHECK(!ImageStore::isValidPath("assets/" + h + ".png"));
    CHECK(!ImageStore::isValidPath("uploads/" + h + ".png\n"));
    CHECK(!ImageStore::isValidPath("uploads/" + h + ".png?x=1"));
    CHECK(!ImageStore::isValidPath("uploads\\" + h + ".png"));
}

static void testSave() {
    std::cout << "[TEST] 3. Simpan ke folder, batas ukuran, nama unik..." << std::endl;
    fs::path dir = fs::temp_directory_path() / ("minerva_img_test_" + std::to_string(std::random_device{}()));
    fs::create_directories(dir);
    std::string err;
    std::string a = ImageStore::save(PNG + std::string(100, 'x'), dir.string(), err);
    CHECK(!a.empty() && err.empty() && ImageStore::isValidPath(a) && a.substr(a.size() - 4) == ".png");
    CHECK(ImageStore::exists(a, dir.string()));
    std::ifstream in(dir / a, std::ios::binary);
    std::string back((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(back == PNG + std::string(100, 'x'));                                  // isi tersimpan utuh
    std::set<std::string> names;
    for (int i = 0; i < 50; ++i) names.insert(ImageStore::save(JPG + "abc", dir.string(), err));
    CHECK(names.size() == 50);                                                   // tidak saling menimpa
    CHECK(!ImageStore::exists("uploads/" + std::string(32, 'a') + ".png", dir.string()));   // sah tapi tidak ada
    CHECK(!ImageStore::exists("../x", dir.string()));

    std::string big = PNG + std::string(ImageStore::kMaxBytes, 'x');
    CHECK(ImageStore::save(big, dir.string(), err).empty() && err.find("512 KB") != std::string::npos);
    std::string justOver = PNG + std::string(ImageStore::kMaxBytes - PNG.size() + 1, 'x');
    CHECK(justOver.size() == ImageStore::kMaxBytes + 1 && ImageStore::save(justOver, dir.string(), err).empty());   // lebih 1 byte ditolak
    std::string exact = PNG + std::string(ImageStore::kMaxBytes - PNG.size(), 'x');
    CHECK(exact.size() == ImageStore::kMaxBytes && !ImageStore::save(exact, dir.string(), err).empty());   // pas batas boleh
    CHECK(ImageStore::save("", dir.string(), err).empty() && err.find("kosong") != std::string::npos);
    CHECK(ImageStore::save("<svg onload=alert(1)>", dir.string(), err).empty() && err.find("PNG") != std::string::npos);
    {   // folder induk adalah berkas biasa, jadi folder unggahan tidak bisa dibuat (berlaku di Windows dan Linux)
        std::ofstream(dir / "berkas.txt") << "x";
        err.clear();
        CHECK(ImageStore::save(PNG, (dir / "berkas.txt").string(), err).empty() && !err.empty());
    }

    // hanya berkas gambar yang tersimpan di folder uploads
    size_t files = 0;
    for (const auto& e : fs::directory_iterator(dir / "uploads")) { (void)e; ++files; }
    CHECK(files == 52);   // 1 + 50 + 1 (pas batas); semua yang ditolak tidak meninggalkan berkas
    std::error_code ec; fs::remove_all(dir, ec);
}

static void testQuestion() {
    std::cout << "[TEST] 4. Question menjaga image_url..." << std::endl;
    Question q(1, 1, "Bendera negara apa ini?");
    CHECK(q.getImageUrl().empty());
    CHECK(q.toJson(false)["image_url"].is_null() && q.toJson(true)["image_url"].is_null());
    const std::string ok = "uploads/0123456789abcdef0123456789abcdef.png";
    CHECK(q.setImageUrl(ok) && q.getImageUrl() == ok);
    CHECK(q.toJson(false)["image_url"] == ok);                                   // pemain juga melihat gambar
    CHECK(!q.setImageUrl("uploads/../../etc/passwd") && q.getImageUrl() == ok);  // ditolak, nilai lama utuh
    CHECK(!q.setImageUrl("javascript:alert(1)") && q.getImageUrl() == ok);
    CHECK(q.setImageUrl("") && q.getImageUrl().empty());                         // kosong = hapus gambar
    CHECK(q.toJson(false)["image_url"].is_null());
}

int main() {
    testDetect();
    testPath();
    testSave();
    testQuestion();
    std::cout << std::endl << "Hasil: " << g_passed << " lulus, " << g_failed << " gagal." << std::endl;
    return g_failed == 0 ? 0 : 1;
}