#include "ImageStore.h"
#include <filesystem>
#include <fstream>
#include <random>
#include <regex>

namespace fs = std::filesystem;

std::string ImageStore::detectExtension(const std::string& b) {
    auto starts = [&](const char* sig, size_t n) { return b.size() >= n && b.compare(0, n, sig, n) == 0; };
    if (starts("\x89PNG\r\n\x1a\n", 8)) return "png";
    if (starts("\xff\xd8\xff", 3)) return "jpg";
    if (starts("GIF87a", 6) || starts("GIF89a", 6)) return "gif";
    if (b.size() >= 12 && b.compare(0, 4, "RIFF") == 0 && b.compare(8, 4, "WEBP") == 0) return "webp";
    return "";
}

bool ImageStore::isValidPath(const std::string& path) {
    static const std::regex re("^uploads/[0-9a-f]{32}\\.(png|jpg|webp|gif)$");
    return std::regex_match(path, re);
}

bool ImageStore::exists(const std::string& path, const std::string& frontendDir) {
    if (!isValidPath(path)) return false;
    std::error_code ec;
    return fs::is_regular_file(fs::path(frontendDir) / path, ec);
}

std::string ImageStore::save(const std::string& bytes, const std::string& frontendDir, std::string& error) {
    if (bytes.empty()) { error = "Berkas gambar kosong."; return ""; }
    if (bytes.size() > kMaxBytes) { error = "Ukuran gambar maksimal 512 KB."; return ""; }
    const std::string ext = detectExtension(bytes);
    if (ext.empty()) { error = "Format gambar harus PNG, JPG, WebP, atau GIF."; return ""; }

    std::error_code ec;
    fs::create_directories(fs::path(frontendDir) / "uploads", ec);
    if (ec) { error = "Gagal menyiapkan folder unggahan."; return ""; }

    std::random_device rd;
    static const char* hex = "0123456789abcdef";
    std::string name;
    for (int i = 0; i < 32; ++i) name += hex[rd() % 16];
    const std::string rel = "uploads/" + name + "." + ext;

    std::ofstream out(fs::path(frontendDir) / rel, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) { error = "Gagal menyimpan gambar."; return ""; }
    return rel;
}