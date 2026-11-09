#pragma once
#ifndef RUN_LOCK_H
#define RUN_LOCK_H

#include <mutex>

// Satu permainan hanya diproses satu request pada satu waktu. Tanpa ini, request paralel
// membaca keadaan yang sama lalu masing-masing menyimpan skor dan koin (balapan baca-ubah-simpan).
inline std::mutex& runLock(int runId) {
    static std::mutex locks[64];
    return locks[static_cast<unsigned>(runId) % 64];
}

#endif // RUN_LOCK_H