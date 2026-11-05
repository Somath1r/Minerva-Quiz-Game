#pragma once
#ifndef IPASSWORDHASHER_H
#define IPASSWORDHASHER_H

#include <string>

// =========================================================================
// INTERFACE: IPasswordHasher
// Konsep OOP: Interface (abstract class tanpa data) + Dependency Inversion.
// AuthService hanya tahu "ada sesuatu yang bisa hash & verifikasi password",
// bukan algoritmanya. Implementasi sekarang: SodiumPasswordHasher (Argon2id).
// Algoritma bisa diganti (atau dipalsukan saat pengujian) tanpa mengubah AuthService.
// =========================================================================

class IPasswordHasher {
public:
    virtual ~IPasswordHasher() = default;

    // Menghasilkan string hash lengkap (sudah berisi garam & parameter)
    virtual std::string hash(const std::string& password) = 0;

    // true jika password cocok dengan hash
    virtual bool verify(const std::string& hash, const std::string& password) = 0;
};

#endif // IPASSWORDHASHER_H