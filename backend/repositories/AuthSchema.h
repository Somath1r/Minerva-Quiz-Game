#pragma once
#ifndef AUTH_SCHEMA_H
#define AUTH_SCHEMA_H

// =========================================================================
// AuthSchema: memastikan tabel untuk login tersedia (dibuat otomatis saat
// server start, aman dijalankan berulang). Tidak menghapus data apa pun.
//   users          : akun (username unik, password_hash, role)
//   auth_sessions  : sesi login (yang disimpan HASH token, bukan token)
//   role_audit     : catatan siapa mengubah peran siapa
//   game_sessions.user_id : menautkan skor ke akun (NULL = tamu)
// =========================================================================

class AuthSchema {
public:
    // true jika semua tabel siap. false jika database tidak mendukung (mis. mode in-memory).
    static bool ensure();
};

#endif // AUTH_SCHEMA_H