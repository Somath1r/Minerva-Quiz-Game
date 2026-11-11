# Minerva Quiz Game

Game kuis berbasis web bertema burung hantu bermahkota dengan gaya pixel retro (teal gelap dan emas). Pemain memilih karakter, menjawab soal melawan waktu, lalu mengumpulkan poin, level, dan koin untuk dibelanjakan di toko. Backend ditulis dengan C++17, frontend dengan HTML, CSS, dan JavaScript tanpa framework.

Proyek ini dibuat untuk praktikum Pemrograman Berorientasi Objek.

## Fitur

- Mode Klasik: pilih kuis dan jumlah soal (10, 15, 20, atau 30), jawab sebelum waktu habis.
- Mode Survival: ronde demi ronde (10 soal per ronde) dari semua kuis, dengan checkpoint.
- Tiga karakter (Knight, Archer, Mage) dengan animasi dan skill pasif di mode survival.
- Level dan rank dari poin, papan peringkat untuk mode Klasik dan Survival.
- Toko bingkai avatar yang dibeli dengan koin.
- Soal bergambar, termasuk tebak bendera.
- Akun: daftar, masuk, atau main sebagai tamu.
- Panel admin: kelola kuis dan soal, kelola pengguna dan peran, beri koin dan poin ke akun untuk pengujian.

## Teknologi

| Bagian | Yang dipakai |
|---|---|
| Backend | C++17, cpp-httplib, nlohmann/json |
| Database | MariaDB atau MySQL (XAMPP) |
| Keamanan | libsodium (hash password Argon2id), token sesi di cookie HttpOnly |
| Frontend | HTML, CSS, JavaScript |
| Build | CMake dan Ninja di MSYS2 UCRT64 |

## Cara menjalankan

Langkah ini untuk Windows dengan MSYS2 dan XAMPP.

### 1. Siapkan alat

Di terminal MSYS2 UCRT64:

```
pacman -S mingw-w64-ucrt-x86_64-toolchain mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-libsodium
```

### 2. Siapkan database

1. Jalankan MySQL di XAMPP.
2. Buat database bernama `quiz_game`.
3. Impor `database/schema.sql`, lalu `database/seed.sql` (lewat phpMyAdmin atau klien MySQL).

Tabel tambahan untuk akun, sesi, dompet koin, dan skor survival dibuat otomatis saat server pertama kali berjalan.

### 3. Atur konfigurasi

Salin `config.example.json` menjadi `config.json`, lalu isi password dan port MySQL sesuai komputermu.

```
{
  "database": {
    "host": "127.0.0.1",
    "port": 3307,
    "user": "root",
    "password": "GANTI_DENGAN_PASSWORD_MYSQL_ANDA",
    "database": "quiz_game"
  },
  "game": {
    "default_hp": 100,
    "base_damage_wrong": 20,
    "server_port": 8080,
    "frontend_dir": "./frontend"
  }
}
```

Catatan: port bawaan XAMPP biasanya 3306. Samakan dengan port MySQL di komputermu. `config.json` tidak ikut ke GitHub karena berisi password.

### 4. Build

```
cmake -B build -G Ninja
cmake --build build
```

Kalau folder XAMPP bukan `C:/xampp/mysql`, tambahkan `-DMYSQL_ROOT="D:/xampp/mysql"` pada perintah pertama.

### 5. Jalankan server

Admin pertama dibuat otomatis saat server mulai, kalau belum ada admin. Isi nama dan password lewat variabel lingkungan (PowerShell):

```
$env:ADMIN_USERNAME="admin"; $env:ADMIN_PASSWORD="password-kuat-anda"; .\build\quiz_server.exe
```

Lalu buka `http://localhost:8080` di browser.

Jika build gagal pada tahap link dengan pesan "Permission denied", matikan dulu `quiz_server.exe` yang masih berjalan.

## Aturan permainan

### Mode Klasik

- Waktu menjawab 20, 30, atau 45 detik sesuai tingkat kesulitan soal, dicek oleh server.
- Jawaban salah atau waktu habis mengurangi HP karakter.
- Skor = jumlah benar x 100 / jumlah soal.
- Akun yang masuk mendapat koin sebesar skor dibagi 2. Tamu bisa bermain tetapi skornya tidak tersimpan.

### Mode Survival (khusus akun yang masuk)

- Satu ronde berisi 10 soal. Makin tinggi ronde, soal makin sulit dan damage makin besar (10 ditambah 2 per ronde, maksimal 20).
- Poin tiap jawaban benar = 10 x nomor ronde.
- Selesai satu ronde, pemain tiba di checkpoint: HP pulih 20, lalu pilih lanjut atau berhenti.
- Berhenti di checkpoint: poin terkumpul menjadi skor dan koin 1 banding 1, dan masuk papan peringkat survival.
- Kalah (HP habis): tidak ada koin. EXP level yang didapat hanya 50% dari poin yang terkumpul (dibulatkan ke bawah), dan hasilnya tetap masuk papan peringkat.
- Batas 30 permainan baru per 10 menit untuk tiap pemain.

### Skill karakter (mode survival)

| Karakter | Skill |
|---|---|
| Knight | Damage yang diterima turun 25%. |
| Archer | Poin tiap jawaban benar naik 25%. |
| Mage | Punya 1 perisai per ronde yang menahan satu serangan dari jawaban salah. Perisai pecah saat kena dan pulih di checkpoint. |

### Level

Poin level didapat dari skor Klasik, EXP Survival, dan tambahan dari admin. Poin awal untuk mencapai level L adalah 50 x L x (L - 1).

## Struktur proyek

```
backend/
  engine/        aturan permainan (RunEngine, SurvivalEngine, aturan level)
  handlers/      endpoint HTTP
  models/        kelas karakter, user, kuis, soal
  repositories/  akses database
  services/      layanan autentikasi
  security/      hash password dan pengaman akses
  interfaces/    antarmuka (IRepository, IPasswordHasher)
  include/       library header-only (cpp-httplib)
frontend/        halaman web dan aset (HTML, CSS, JS, sprite)
database/        schema.sql dan seed.sql
docs/            dokumentasi (OOP.md, AUTH.md)
config.example.json
CMakeLists.txt
```

## Penerapan OOP

- Abstraksi: `Character` dan `User` adalah kelas abstrak; `AuthService` menyembunyikan logika login dari handler HTTP.
- Pewarisan: `Knight`, `Archer`, `Mage` mewarisi `Character`; `Guest`, `Player`, `Admin` mewarisi `User`.
- Polimorfisme: tiap karakter menjawab `getHitAnimation()`, `getSpecialTrait()`, dan skill pasifnya sendiri (`damagePercent()`, `pointsPercent()`, `hasShield()`). Tiap peran menjawab `canManageQuizzes()` dan `canPlaySurvival()` dengan cara berbeda.
- Enkapsulasi: hash password hanya ada di lapisan penyimpanan dan tidak pernah dikirim ke klien.
- Antarmuka dan injeksi dependensi: `IPasswordHasher` dan `IRepository`; `AuthService` menerima hasher dari luar.
- Factory: `CharacterFactory` dan `UserFactory` membuat objek sesuai jenisnya.

Penjelasan lebih lengkap ada di `docs/OOP.md` dan `docs/AUTH.md`.

## Keamanan

- Password di-hash dengan Argon2id. Token sesi disimpan di database hanya dalam bentuk hash.
- Cookie sesi `HttpOnly` dan `SameSite=Strict`, serta pemeriksaan header Origin untuk mencegah CSRF.
- Semua query memakai prepared statement.
- Pembatas percobaan login dan pembuatan akun.
- Peran dibaca dari database pada setiap permintaan, dan semua endpoint admin dijaga.
- Kunci jawaban tidak pernah dikirim ke browser, dan timer dicek oleh server.

## Menjalankan tes

Setelah build, jalankan dari folder proyek:

```
.\build\run_tests.exe
.\build\auth_tests.exe
.\build\survival_tests.exe
.\build\selector_tests.exe
.\build\survival_rule_tests.exe
```

Tes yang memakai database dilewati otomatis kalau MySQL tidak aktif.

## Catatan

- Server mendengarkan di port 8080 dan memakai HTTP biasa. Untuk dipakai di jaringan umum, letakkan di belakang proxy HTTPS.
- Folder `asset_mentah/` (gambar mentah dari generator) tidak ikut ke GitHub.
