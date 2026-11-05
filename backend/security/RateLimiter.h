#pragma once
#ifndef RATE_LIMITER_H
#define RATE_LIMITER_H

#include <chrono>
#include <map>
#include <mutex>
#include <string>

// =========================================================================
// CLASS: RateLimiter
// Membatasi percobaan berulang (anti brute force). Setelah `maxAttempts`
// kegagalan dalam `windowSeconds`, kunci tersebut diblokir selama windowSeconds.
// Disimpan di memori & thread-safe (server memakai banyak thread).
// Dipakai dengan kunci seperti "IP|username" atau hanya "IP".
// =========================================================================

class RateLimiter {
public:
    using Clock = std::chrono::steady_clock;

    RateLimiter(int maxAttempts, int windowSeconds)
        : maxAttempts_(maxAttempts), window_(std::chrono::seconds(windowSeconds)) {}

    // true jika kunci sedang diblokir; retryAfterSeconds diisi sisa waktu tunggu
    bool isBlocked(const std::string& key, int& retryAfterSeconds) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = entries_.find(key);
        if (it == entries_.end()) return false;
        auto now = Clock::now();
        if (it->second.blockedUntil > now) {
            retryAfterSeconds = static_cast<int>(
                std::chrono::duration_cast<std::chrono::seconds>(it->second.blockedUntil - now).count()) + 1;
            return true;
        }
        return false;
    }

    // Catat satu kegagalan (atau satu percobaan, untuk pembatasan registrasi)
    void recordFailure(const std::string& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto now = Clock::now();
        if (entries_.size() > 20000) cleanup(now);   // cegah memori membengkak
        Entry& e = entries_[key];
        if (e.failures == 0 || now - e.windowStart > window_) {
            e.failures = 0;
            e.windowStart = now;
        }
        e.failures++;
        if (e.failures >= maxAttempts_) {
            e.blockedUntil = now + window_;
            e.failures = 0;
        }
    }

    // Hapus catatan (misal setelah login berhasil)
    void reset(const std::string& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.erase(key);
    }

private:
    struct Entry {
        int failures = 0;
        Clock::time_point windowStart{};
        Clock::time_point blockedUntil{};
    };

    void cleanup(Clock::time_point now) {
        for (auto it = entries_.begin(); it != entries_.end();) {
            if (it->second.blockedUntil <= now && now - it->second.windowStart > window_) it = entries_.erase(it);
            else ++it;
        }
    }

    int maxAttempts_;
    Clock::duration window_;
    std::map<std::string, Entry> entries_;
    std::mutex mutex_;
};

#endif // RATE_LIMITER_H