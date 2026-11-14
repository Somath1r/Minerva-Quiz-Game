cmake_minimum_required(VERSION 3.15)
project(QuizGameApp VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Opsi peringatan kompilasi
if (MSVC)
    add_compile_options(/W4 /EHsc /utf-8)
else()
    add_compile_options(-Wall -Wextra -pedantic -Wno-unused-parameter)
endif()

# Header include paths
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/backend
    ${CMAKE_CURRENT_SOURCE_DIR}/backend/include
)

# Optional vcpkg package integration
find_package(nlohmann_json CONFIG QUIET)
find_package(httplib CONFIG QUIET)


# ---------------------------------------------------------------------------
# DUKUNGAN MYSQL / MARIADB (XAMPP)
# Jika header & library client tidak ditemukan, build tetap jalan tetapi
# memakai penyimpanan in-memory (dan server akan menampilkan peringatan jelas).
# Folder XAMPP bisa diubah: cmake -B build -DMYSQL_ROOT="D:/xampp/mysql"
# ---------------------------------------------------------------------------
option(USE_MYSQL "Aktifkan koneksi MySQL/MariaDB sungguhan" ON)
set(MYSQL_ROOT "C:/xampp/mysql" CACHE PATH "Folder instalasi MySQL/MariaDB (XAMPP)")
set(MYSQL_ENABLED OFF)

if (USE_MYSQL)
    find_path(MYSQL_INCLUDE_DIR
        NAMES mysql.h
        PATHS
            "${MYSQL_ROOT}/include"
            "${MYSQL_ROOT}/include/mysql"
            "${MYSQL_ROOT}/include/mariadb"
            "C:/msys64/ucrt64/include/mariadb"
            "/usr/include/mariadb"
        NO_DEFAULT_PATH
    )

    find_library(MYSQL_LIBRARY
        NAMES mariadb libmariadb
        PATHS
            "${MYSQL_ROOT}/lib"
            "C:/msys64/ucrt64/lib"
            "/usr/lib/x86_64-linux-gnu"
        NO_DEFAULT_PATH
    )

    if (MYSQL_INCLUDE_DIR AND MYSQL_LIBRARY)
        set(MYSQL_ENABLED ON)
        message(STATUS "MariaDB client: include=${MYSQL_INCLUDE_DIR}")
        message(STATUS "MariaDB client: lib=${MYSQL_LIBRARY}")
    else()
        message(WARNING
            "MariaDB client tidak ditemukan. "
            "include='${MYSQL_INCLUDE_DIR}', lib='${MYSQL_LIBRARY}'"
        )
    endif()
endif()

# ---------------------------------------------------------------------------
# LIBSODIUM (hashing password Argon2id untuk fitur login)
# Windows (MSYS2 UCRT64): pacman -S mingw-w64-ucrt-x86_64-libsodium
# Folder lain: cmake -B build -DSODIUM_ROOT="C:/path/libsodium"
# ---------------------------------------------------------------------------
set(SODIUM_ROOT "C:/msys64/ucrt64" CACHE PATH "Folder instalasi libsodium")
find_path(SODIUM_INCLUDE_DIR NAMES sodium.h PATHS "${SODIUM_ROOT}/include")
find_library(SODIUM_LIBRARY NAMES sodium libsodium PATHS "${SODIUM_ROOT}/lib")
if (NOT SODIUM_INCLUDE_DIR OR NOT SODIUM_LIBRARY)
    message(FATAL_ERROR
        "libsodium tidak ditemukan (dibutuhkan untuk login).\n"
        "Windows MSYS2: buka terminal 'MSYS2 UCRT64' lalu jalankan:\n"
        "    pacman -S mingw-w64-ucrt-x86_64-libsodium\n"
        "lalu ulangi build. Jika terpasang di folder lain: -DSODIUM_ROOT=\"folder\".")
endif()
message(STATUS "libsodium: include=${SODIUM_INCLUDE_DIR} lib=${SODIUM_LIBRARY}")

# Menyiapkan satu target: MySQL, libsodium, library sistem, DLL runtime
function(configure_target target)
    # --- MySQL ---
    if (MYSQL_ENABLED)
        target_compile_definitions(${target} PRIVATE USE_MYSQL)
        target_include_directories(${target} PRIVATE "${MYSQL_INCLUDE_DIR}")
        target_link_libraries(${target} PRIVATE "${MYSQL_LIBRARY}")

        if (WIN32)
            get_filename_component(_mysql_lib_dir "${MYSQL_LIBRARY}" DIRECTORY)
            find_file(MYSQL_RUNTIME_DLL NAMES libmariadb.dll libmysql.dll
                PATHS "${_mysql_lib_dir}" "${_mysql_lib_dir}/../bin" "${MYSQL_ROOT}/bin" "${MYSQL_ROOT}/lib"
                NO_DEFAULT_PATH)
            if (MYSQL_RUNTIME_DLL)
                add_custom_command(TARGET ${target} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${MYSQL_RUNTIME_DLL}" "$<TARGET_FILE_DIR:${target}>")
            endif()
        endif()
    endif()

    # --- libsodium ---
    target_include_directories(${target} PRIVATE "${SODIUM_INCLUDE_DIR}")
    target_link_libraries(${target} PRIVATE "${SODIUM_LIBRARY}")
    if (WIN32)
        get_filename_component(_sodium_lib_dir "${SODIUM_LIBRARY}" DIRECTORY)
        file(GLOB _sodium_dlls "${_sodium_lib_dir}/../bin/libsodium*.dll")
        foreach (_dll ${_sodium_dlls})
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_dll}" "$<TARGET_FILE_DIR:${target}>")
        endforeach()
    endif()

    # --- sistem ---
    if (WIN32)
        target_link_libraries(${target} PRIVATE ws2_32 crypt32)
        target_compile_definitions(${target} PRIVATE _WIN32_WINNT=0x0A00)   # dibutuhkan httplib
    else()
        target_link_libraries(${target} PRIVATE pthread)
    endif()

    if (TARGET nlohmann_json::nlohmann_json)
        target_link_libraries(${target} PRIVATE nlohmann_json::nlohmann_json)
    endif()

    # config.json disalin ke folder output bila ada
    if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/config.json")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/config.json"
            "$<TARGET_FILE_DIR:${target}>/config.json")
    endif()
endfunction()

# ---------------------------------------------------------------------------
# DAFTAR SOURCE
# ---------------------------------------------------------------------------
# Inti data + game (dipakai server dan semua tes)
set(CORE_SOURCES
    backend/db.cpp
    backend/services/ImageStore.cpp
    backend/models/Option.cpp
    backend/models/Question.cpp
    backend/models/Quiz.cpp
    backend/models/Character.cpp
    backend/models/Knight.cpp
    backend/models/Archer.cpp
    backend/models/Mage.cpp
    backend/models/Angel.cpp
    backend/models/Demon.cpp
    backend/models/CharacterFactory.cpp
    backend/models/GameSession.cpp
    backend/repositories/QuizRepository.cpp
    backend/repositories/QuestionRepository.cpp
    backend/repositories/OptionRepository.cpp
    backend/repositories/CharacterRepository.cpp
    backend/repositories/SessionRepository.cpp
    backend/repositories/RunRepository.cpp
    backend/engine/GameEngine.cpp
    backend/engine/QuestionSelector.cpp
    backend/engine/SurvivalRules.cpp
    backend/engine/LevelRules.cpp
    backend/engine/ShopCatalog.cpp
    backend/repositories/ShopRepository.cpp
    backend/engine/RunEngine.cpp
    backend/repositories/SurvivalRepository.cpp
    backend/engine/SurvivalEngine.cpp
)

# Fitur login
set(AUTH_SOURCES
    backend/models/User.cpp
    backend/security/SodiumPasswordHasher.cpp
    backend/repositories/UserRepository.cpp
    backend/repositories/AuthSessionRepository.cpp
    backend/repositories/AuthSchema.cpp
    backend/services/AuthService.cpp
)

add_executable(quiz_server
    backend/main.cpp
    backend/handlers/ApiHandlers.cpp
    backend/handlers/AuthHandlers.cpp
    backend/security/AuthGuard.cpp
    ${CORE_SOURCES}
    ${AUTH_SOURCES}
)
configure_target(quiz_server)

# Tes otomatis lama (OOP & game)
add_executable(test_suite backend/test_suite.cpp ${CORE_SOURCES})
configure_target(test_suite)

# Tes otomatis login (tidak memakai assert, jadi tetap jalan di build Release)
add_executable(auth_tests backend/test_auth.cpp ${CORE_SOURCES} ${AUTH_SOURCES})
configure_target(auth_tests)

# Tes penyimpanan gambar soal (tanpa database)
add_executable(image_tests backend/test_images.cpp ${CORE_SOURCES})
configure_target(image_tests)

# Tes pemilihan soal (tanpa database)
add_executable(selector_tests backend/test_selector.cpp ${CORE_SOURCES})
configure_target(selector_tests)

# Tes aturan survival (tanpa database)
add_executable(survival_rule_tests backend/test_survival_rules.cpp ${CORE_SOURCES})
configure_target(survival_rule_tests)

# Tes aturan level (tanpa database)
add_executable(level_rule_tests backend/test_level_rules.cpp ${CORE_SOURCES})
configure_target(level_rule_tests)

# Tes mesin permainan (butuh MySQL, dilewati bila tidak aktif)
add_executable(run_tests backend/test_runs.cpp ${CORE_SOURCES} ${AUTH_SOURCES})
configure_target(run_tests)

# Tes mesin survival (butuh MySQL, dilewati bila tidak aktif)
add_executable(survival_tests backend/test_survival.cpp ${CORE_SOURCES} ${AUTH_SOURCES})
configure_target(survival_tests)

enable_testing()
add_test(NAME oop_and_game COMMAND test_suite)
add_test(NAME auth COMMAND auth_tests)
add_test(NAME selector COMMAND selector_tests)
add_test(NAME runs COMMAND run_tests)
add_test(NAME survival_rules COMMAND survival_rule_tests)
add_test(NAME level_rules COMMAND level_rule_tests)
add_test(NAME survival COMMAND survival_tests)
add_test(NAME images COMMAND image_tests)
