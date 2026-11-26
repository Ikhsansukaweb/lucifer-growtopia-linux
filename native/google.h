// lucifer/google.h — Alur login Google Growtopia via dashboard resmi (C++ native).
#pragma once

#include <string>
#include <unordered_map>

namespace lucifer {

struct GoogleDashboardSession {
    bool ok = false;
    std::string oauth_url;
    std::string state;
    std::unordered_map<std::string, std::string> cookies;
    std::string error;
};

struct GoogleTokenResult {
    bool ok = false;
    std::string token;
    std::string message;
    std::string raw;
};

// SHA-256 hex (huruf kecil, 64 char).
std::string sha256_hex(const std::string &input);

// Rumus klv resmi Growtopia:
// sha256(sha256(game_version)+S0 + sha256(hash)+S1 + sha256(protocol)+S2 + sha256(rid)+S3)
std::string generate_klv(const std::string &game_version,
                         const std::string &hash_val,
                         const std::string &rid,
                         const std::string &protocol);

// Bangun blob client_data (`key|value\n`) dengan identitas mobile (3,1,1).
std::string build_client_data(int protocol = 225,
                              const std::string &version = "5.58",
                              const std::string &meta = "",
                              const std::string &rid = "",
                              const std::string &mac = "",
                              const std::string &wk = "");

// Ambil `meta` dari server_data.php (kosong jika gagal).
std::string fetch_server_meta(int timeout_sec = 10);

// Langkah 1+2 alur Zephyr/PC:
//   POST /player/login/dashboard?valKey=... (body = url_encode(client_data))
//   -> cari /google/redirect?token=...
//   -> GET (tanpa redirect) -> 302 Location: accounts.google.com/o/oauth2/auth?...
GoogleDashboardSession create_google_dashboard_session(int protocol = 225,
                                                       const std::string &version = "5.58",
                                                       int timeout_sec = 15);

// Langkah 5: tukar `code` + `state` (+ cookie sesi) di /google/callback -> JSON `token`.
GoogleTokenResult exchange_google_code(
    const std::string &code,
    const std::string &state,
    const std::unordered_map<std::string, std::string> &cookies = {},
    int timeout_sec = 25);

}  // namespace lucifer
