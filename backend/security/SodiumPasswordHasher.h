#pragma once
#ifndef SODIUM_PASSWORD_HASHER_H
#define SODIUM_PASSWORD_HASHER_H

#include "../interfaces/IPasswordHasher.h"
#include <string>

// =========================================================================
// CLASS: SodiumPasswordHasher
// Konsep OOP: Realisasi interface IPasswordHasher (polimorfisme).
// Memakai libsodium: Argon2id, algoritma hashing password yang direkomendasikan
// OWASP. Garam acak dibuat otomatis dan tersimpan di dalam string hash.
// =========================================================================

class SodiumPasswordHasher : public IPasswordHasher {
public:
    SodiumPasswordHasher();
    ~SodiumPasswordHasher() override = default;

    std::string hash(const std::string& password) override;
    bool verify(const std::string& hash, const std::string& password) override;
};

#endif // SODIUM_PASSWORD_HASHER_H