// Uji unit + live opsional untuk modul google native (C++).
#include "../google.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int g_lulus = 0;
int g_gagal = 0;

void cek(const char *nama, bool ok, const std::string &info = "") {
    if (ok) {
        ++g_lulus;
        std::printf("  ✓ %s%s%s\n", nama, info.empty() ? "" : "  ", info.c_str());
    } else {
        ++g_gagal;
        std::printf("  ✗ %s%s%s\n", nama, info.empty() ? "" : "  ", info.c_str());
    }
}

}  // namespace

int main(int argc, char **argv) {
    std::printf("== UJI GOOGLE OAUTH NATIVE ==\n");

    // 1. klv cocok dengan implementasi C/Python resmi
    std::string k1 = lucifer::generate_klv("5.4", "123456789", "0123456789ABCDEF0123456789ABCDEF", "225");
    cek("klv panjang 64 hex", k1.size() == 64, k1.substr(0, 16) + "...");
    cek("klv deterministik",
        k1 == lucifer::generate_klv("5.4", "123456789", "0123456789ABCDEF0123456789ABCDEF", "225"));

    // 2. build_client_data identitas mobile
    std::string cd = lucifer::build_client_data(
        225, "5.58", "META_TEST",
        "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",
        "02:11:22:33:44:55",
        "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB");
    cek("client_data memuat platformID|3,1,1",
        cd.find("platformID|3,1,1") != std::string::npos);
    cek("client_data memuat meta|META_TEST",
        cd.find("meta|META_TEST") != std::string::npos);
    cek("client_data memuat klv|",
        cd.find("klv|") != std::string::npos);

    // 3. exchange_google_code validasi input kosong
    auto empty_res = lucifer::exchange_google_code("", "");
    cek("code kosong ditolak", !empty_res.ok);

    // 4. Uji live ke login.growtopiagame.com jika --live diberikan
    bool live = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--live") == 0) live = true;
    }
    if (live) {
        std::printf("== UJI LIVE DASHBOARD GOOGLE ==\n");
        auto ses = lucifer::create_google_dashboard_session();
        cek("create_google_dashboard_session ok", ses.ok, ses.error);
        cek("oauth_url -> accounts.google.com",
            ses.oauth_url.find("accounts.google.com/o/oauth2/auth") != std::string::npos,
            ses.oauth_url.substr(0, 80));
        cek("state > 100 char", ses.state.size() > 100, std::to_string(ses.state.size()));
        cek("cookie growtopia_game_session ada",
            ses.cookies.find("growtopia_game_session") != ses.cookies.end());
    }

    std::printf("\n lulus: %d   gagal: %d\n", g_lulus, g_gagal);
    return g_gagal == 0 ? 0 : 1;
}
