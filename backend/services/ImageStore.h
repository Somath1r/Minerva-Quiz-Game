#pragma once
#ifndef IMAGE_STORE_H
#define IMAGE_STORE_H

#include <string>

// =========================================================================
// ImageStore: menyimpan gambar soal yang diunggah admin.
// Jenis file ditentukan dari ISI file (magic bytes), bukan dari nama atau header klien.
// SVG sengaja tidak diterima karena bisa memuat skrip.
// =========================================================================

class ImageStore {
public:
    static constexpr size_t kMaxBytes = 512 * 1024;

    // "png", "jpg", "webp", "gif", atau "" bila bukan gambar yang didukung.
    static std::string detectExtension(const std::string& bytes);

    // Hanya bentuk "uploads/<32 huruf hex>.<png|jpg|webp|gif>" yang sah (mencegah path traversal).
    static bool isValidPath(const std::string& path);

    // Apakah berkas untuk path itu ada di folder frontend.
    static bool exists(const std::string& path, const std::string& frontendDir);

    // Simpan ke <frontendDir>/uploads. Mengembalikan path relatif, atau "" dengan pesan di error.
    static std::string save(const std::string& bytes, const std::string& frontendDir, std::string& error);
};

#endif // IMAGE_STORE_H