#include "QuestionSelector.h"
#include <algorithm>
#include <cmath>

namespace
{
    // 0 = easy, 1 = normal, 2 = hard
    int levelOf(const std::string &d) { return d == "easy" ? 0 : (d == "hard" ? 2 : 1); }

    // Urutan tingkat pengganti saat jatah suatu tingkat kurang.
    const int FALLBACK[3][2] = {{1, 2}, {0, 2}, {1, 0}};
}

bool QuestionSelector::isAllowedCount(int n)
{
    return n == 10 || n == 15 || n == 20 || n == 30;
}

SelectionResult QuestionSelector::select(const std::vector<Question> &pool, int n, std::mt19937 &rng)
{
    SelectionResult r;
    if (!isAllowedCount(n))
    {
        r.error = "Jumlah soal harus 10, 15, 20, atau 30.";
        return r;
    }
    if (static_cast<int>(pool.size()) < n)
    {
        r.error = "Kuis hanya punya " + std::to_string(pool.size()) + " soal, kurang dari " + std::to_string(n) + ".";
        return r;
    }

    int easy = static_cast<int>(std::lround(n * 0.25));
    int hard = static_cast<int>(std::lround(n * 0.30));
    return pickByQuota(pool, easy, n - easy - hard, hard, rng);
}

SelectionResult QuestionSelector::pickByQuota(const std::vector<Question> &pool, int easy, int normal, int hard, std::mt19937 &rng)
{
    SelectionResult r;
    std::vector<Question> bucket[3];
    for (const auto &q : pool)
        bucket[levelOf(q.getDifficulty())].push_back(q);
    for (auto &b : bucket)
        std::shuffle(b.begin(), b.end(), rng);

    const int quota[3] = {easy, normal, hard};

    // Tahap 1: ambil sesuai jatah. Tahap 2: kekurangan diambil dari sisa tingkat terdekat.
    std::vector<Question> picked;
    int missing[3];
    for (int l = 0; l < 3; ++l)
    {
        int take = std::min(quota[l], static_cast<int>(bucket[l].size()));
        picked.insert(picked.end(), bucket[l].begin(), bucket[l].begin() + take);
        bucket[l].erase(bucket[l].begin(), bucket[l].begin() + take);
        missing[l] = quota[l] - take;
    }
    for (int l : {2, 0, 1})
    {
        for (int f : FALLBACK[l])
        {
            int take = std::min(missing[l], static_cast<int>(bucket[f].size()));
            picked.insert(picked.end(), bucket[f].begin(), bucket[f].begin() + take);
            bucket[f].erase(bucket[f].begin(), bucket[f].begin() + take);
            missing[l] -= take;
        }
    }

    // Urut mudah -> sedang -> sulit; di dalam satu tingkat tetap acak.
    std::shuffle(picked.begin(), picked.end(), rng);
    std::stable_sort(picked.begin(), picked.end(), [](const Question &a, const Question &b)
                     { return levelOf(a.getDifficulty()) < levelOf(b.getDifficulty()); });

    for (auto &q : picked)
    {
        auto opts = q.getOptions();
        std::shuffle(opts.begin(), opts.end(), rng);
        q.setOptions(opts);
    }

    r.ok = true;
    r.questions = std::move(picked);
    return r;
}