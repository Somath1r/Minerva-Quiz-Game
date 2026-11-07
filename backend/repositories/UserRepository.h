#pragma once
#ifndef USER_REPOSITORY_H
#define USER_REPOSITORY_H

#include "../interfaces/IRepository.h"
#include "../models/User.h"
#include <optional>
#include <string>
#include <vector>

// =========================================================================
// REPOSITORY: UserRepository
// Konsep OOP: Mengimplementasikan IRepository<UserAccount> (Repository pattern).
// Semua query memakai prepared statement (aman dari SQL Injection).
// =========================================================================

class UserRepository : public IRepository<UserAccount> {
public:
    UserRepository() = default;
    ~UserRepository() override = default;

    std::vector<UserAccount> findAll() override;
    std::optional<UserAccount> findById(int id) override;
    bool save(UserAccount& account) override;   // INSERT akun baru (id diisi setelahnya)
    bool remove(int id) override;
    // Hapus akun beserta jejaknya: sesi login, skor klasik, run klasik dan survival.
    // (skor survival dan dompet ikut terhapus lewat ON DELETE CASCADE)
    bool removeWithData(int id);

    std::optional<UserAccount> findByUsername(const std::string& username);
    int countAdmins();
    bool updateRole(int id, Role role);
    bool logRoleChange(int actorId, int targetId, Role oldRole, Role newRole);
};

#endif // USER_REPOSITORY_H