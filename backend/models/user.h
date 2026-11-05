#pragma once
#ifndef USER_H
#define USER_H

#include "Entity.h"
#include <memory>
#include <optional>
#include <string>

// =========================================================================
// MODEL PENGGUNA & PERAN
// Konsep OOP:
//  - Abstraksi      : User adalah abstract class (ada pure virtual role()).
//  - Pewarisan      : Guest <- User, Player <- User, Admin <- Player (admin juga pemain).
//  - Polimorfisme   : method izin (canManageQuizzes(), canPlaySurvival(), ...)
//                     dijawab berbeda oleh tiap turunan. Server cukup bertanya
//                     ke objeknya, tanpa deretan if (role == "admin").
//  - Enkapsulasi    : data hanya lewat getter; password hash TIDAK ada di User.
//  - Factory        : UserFactory membuat objek yang tepat dari nilai Role.
// =========================================================================

enum class Role { Guest, Player, Admin };

std::string roleToString(Role role);
std::optional<Role> roleFromString(const std::string& text);

class User : public Entity {
protected:
    std::string name_;

public:
    User(int id, const std::string& name) : Entity(id), name_(name) {}
    ~User() override = default;

    const std::string& getName() const { return name_; }

    virtual Role role() const = 0;   // abstrak: setiap peran wajib menjawab

    // Izin (default: tidak boleh). Turunan meng-override sesuai haknya.
    virtual bool canManageQuizzes() const { return false; }
    virtual bool canPlaySurvival() const { return false; }
    virtual bool canSubmitToLeaderboard() const { return false; }
    virtual bool isGuest() const { return false; }

    nlohmann::json toJson() const override;
};

// Tamu: hanya mode Klasik, skor tidak masuk papan peringkat.
class Guest : public User {
public:
    Guest(const std::string& name) : User(0, name) {}
    Role role() const override { return Role::Guest; }
    bool isGuest() const override { return true; }
};

// Pemain terdaftar: boleh survival & masuk papan peringkat.
class Player : public User {
public:
    Player(int id, const std::string& name) : User(id, name) {}
    Role role() const override { return Role::Player; }
    bool canPlaySurvival() const override { return true; }
    bool canSubmitToLeaderboard() const override { return true; }
};

// Admin: semua hak pemain + mengelola kuis & pengguna.
class Admin : public Player {
public:
    Admin(int id, const std::string& name) : Player(id, name) {}
    Role role() const override { return Role::Admin; }
    bool canManageQuizzes() const override { return true; }
};

class UserFactory {
public:
    static std::unique_ptr<User> create(Role role, int id, const std::string& name);
};

// Baris tabel `users` (entitas data yang disimpan). Berbeda dari User:
// UserAccount membawa password hash dan hanya dipakai di lapisan penyimpanan.
class UserAccount : public Entity {
private:
    std::string username_;
    std::string passwordHash_;
    Role role_ = Role::Player;
    std::string createdAt_;

public:
    UserAccount() = default;
    UserAccount(int id, const std::string& username, const std::string& passwordHash,
                Role role, const std::string& createdAt = "")
        : Entity(id), username_(username), passwordHash_(passwordHash), role_(role), createdAt_(createdAt) {}

    const std::string& getUsername() const { return username_; }
    const std::string& getPasswordHash() const { return passwordHash_; }
    Role getRole() const { return role_; }
    void setRole(Role role) { role_ = role; }
    const std::string& getCreatedAt() const { return createdAt_; }

    // Hash password sengaja TIDAK ikut diserialisasi
    nlohmann::json toJson() const override;
};

#endif // USER_H