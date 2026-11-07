#pragma once
#ifndef QUESTION_SELECTOR_H
#define QUESTION_SELECTOR_H

#include <random>
#include <string>
#include <vector>
#include "../models/Question.h"

// =========================================================================
// QuestionSelector: memilih soal untuk satu permainan klasik.
// Jatah tingkat: 25% mudah, 30% sulit, sisanya sedang (10 soal = 3/4/3).
// Kalau satu tingkat kurang, diganti dari tingkat terdekat. Hasil diurutkan
// mudah -> sedang -> sulit, dan urutan pilihan jawaban diacak.
// Tidak memakai database, jadi mudah dites. Generator acak dikirim dari luar.
// =========================================================================

struct SelectionResult {
    bool ok = false;
    std::string error;
    std::vector<Question> questions;
};

class QuestionSelector {
public:
    static bool isAllowedCount(int n);   // 10, 15, 20, atau 30
        static SelectionResult select(const std::vector<Question>& pool, int n, std::mt19937& rng);
    // Dipakai juga oleh mode survival: ambil easy + normal + hard soal sesuai jatah (kekurangan diganti tingkat terdekat).
    // Pemanggil wajib memastikan jumlah soal di pool minimal sama dengan jumlah jatah.
    static SelectionResult pickByQuota(const std::vector<Question>& pool, int easy, int normal, int hard, std::mt19937& rng);
};

#endif // QUESTION_SELECTOR_H