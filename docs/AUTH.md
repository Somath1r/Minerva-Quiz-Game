# Sistem Login (Autentikasi & Otorisasi)

## Peran
| Peran  | Mode Klasik | Mode Survival | Papan peringkat | Kelola kuis & pengguna |
|--------|:-----------:|:-------------:|:---------------:|:----------------------:|
| Tamu   | ya          | tidak         | tidak           | tidak                  |
| Pemain | ya          | ya            | ya              | tidak                  |
| Admin  | ya          | ya            | ya              | ya                     |

## Penerapan OOP
- **Abstraksi**: `User` adalah abstract class (pure virtual `role()`); `AuthService` menyembunyikan seluruh logika login dari handler HTTP.
- **Pewarisan**: `Guest <- User`, `Player <- User`, `Admin <- Player`; `User <- Entity <- ISerializable`.
- **Polimorfisme**: `canManageQuizzes()`, `canPlaySurvival()`, `canSubmitToLeaderboard()` dijawab berbeda tiap peran. `AuthGuard::requireAdmin()` cukup bertanya `user->canManageQuizzes()`.
- **Enkapsulasi**: password hash hanya ada di `UserAccount` (lapisan penyimpanan) dan tidak pernah diserialisasi ke JSON.
- **Interface**: `IPasswordHasher` (implementasi `SodiumPasswordHasher`, Argon2id) dan `IRepository<UserAccount>` (`UserRepository`).
- **Factory**: `UserFactory::create(Role, id, name)`.
- **Dependency Injection**: `AuthService` menerima `IPasswordHasher&`.

## Endpoint
| Method | Path | Akses | Keterangan |
|---|---|---|---|
| POST | /api/auth/register | publik | daftar sebagai pemain (peran selalu `player`) |
| POST | /api/auth/login | publik | masuk |
| POST | /api/auth/guest | publik | masuk sebagai tamu |
| POST | /api/auth/logout | siapa saja | keluar |
| GET | /api/auth/me | login | identitas & izin |
| GET | /api/admin/users | admin | daftar pengguna |
| PATCH | /api/admin/users/{id}/role | admin | ubah peran `admin`/`player` |
| DELETE | /api/admin/users/{id} | admin | hapus akun (tidak bisa menghapus akun sendiri) |
| POST | /api/admin/users/{id}/grant | admin | beri atau kurangi koin dan poin (untuk uji coba) |
| POST/PUT/DELETE | /api/quizzes, /api/questions, /api/options ... | admin | pengelolaan kuis |
| GET | /api/quizzes/{id}/questions | admin | berisi kunci jawaban |

## Keamanan yang diterapkan
- Password di-hash Argon2id (libsodium), 8-72 karakter. Hash tidak pernah dikirim ke klien.
- Token sesi 32 byte acak; di database hanya disimpan hash SHA-256-nya. Cookie `HttpOnly; SameSite=Strict`.
- Pesan login salah sengaja sama untuk "akun tidak ada" dan "password salah"; waktu verifikasi disamakan.
- Pembatas percobaan: 5 gagal per (IP+username) dan 30 per IP dalam 15 menit -> HTTP 429 + `Retry-After`. Daftar akun dibatasi 10 per jam per IP, masuk sebagai tamu 40 per jam per IP.
- Permainan baru (Klasik dan Survival) dibatasi 30 per 10 menit per sesi login.
- Anti-CSRF: header `Origin` harus sama dengan `Host`; endpoint auth/admin hanya menerima `application/json`.
- Header keamanan (CSP, X-Frame-Options, nosniff, Referrer-Policy), batas body 64 KB, timeout baca/tulis, jumlah thread dibatasi.
- Peran dibaca dari database pada setiap request, jadi perubahan peran langsung berlaku.
- Admin terakhir tidak bisa diturunkan; setiap perubahan peran dicatat di tabel `role_audit`.
- Semua query memakai prepared statement.

## Menjalankan
1. Pasang libsodium (MSYS2 UCRT64): `pacman -S mingw-w64-ucrt-x86_64-libsodium`
2. Build ulang (`cmake -B build ...` lalu `cmake --build build`).
3. Admin pertama dibuat otomatis saat server start jika belum ada admin:
   - PowerShell: `$env:ADMIN_USERNAME="admin"; $env:ADMIN_PASSWORD="password-kuat-anda"; .\build\quiz_server.exe`
   - MSYS2 UCRT64 (bash): `export ADMIN_USERNAME=admin ADMIN_PASSWORD="password-kuat-anda"; ./build/quiz_server.exe`
   - atau di `config.json`: `"auth": { "admin_username": "admin", "admin_password": "..." }` (jangan commit password asli).
4. Tabel `users`, `auth_sessions`, `role_audit`, tabel permainan, dompet, dan item toko, serta kolom `game_sessions.user_id`, `questions.difficulty`, dan `questions.image_url` dibuat otomatis saat server start. Karakter Angel dan Demon juga ditambahkan otomatis.
5. Tes: `build\auth_tests.exe` (tes tanpa database tetap jalan; tes database dilewati jika MySQL tidak aktif).
