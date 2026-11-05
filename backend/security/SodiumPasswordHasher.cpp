#include "SodiumPasswordHasher.h"
#include <sodium.h>
#include <mutex>
#include <stdexcept>

namespace {
// Argon2id memakai ~64 MB RAM per proses hash. Dengan mutex ini hanya satu hash
// berjalan pada satu waktu, sehingga banjir request login tidak bisa menghabiskan RAM.
std::mutex g_hashMutex;
}

SodiumPasswordHasher::SodiumPasswordHasher() {
    if (sodium_init() < 0) {
        throw std::runtime_error("libsodium gagal diinisialisasi");
    }
}

std::string SodiumPasswordHasher::hash(const std::string& password) {
    std::lock_guard<std::mutex> lock(g_hashMutex);
    char out[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(out, password.c_str(), password.size(),
                          crypto_pwhash_OPSLIMIT_INTERACTIVE,
                          crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0) {
        throw std::runtime_error("hash password gagal (memori tidak cukup?)");
    }
    return std::string(out);
}

bool SodiumPasswordHasher::verify(const std::string& hash, const std::string& password) {
    std::lock_guard<std::mutex> lock(g_hashMutex);
    return crypto_pwhash_str_verify(hash.c_str(), password.c_str(), password.size()) == 0;
}