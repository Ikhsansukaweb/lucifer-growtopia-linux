// lucifer/google.cpp — Alur login Google Growtopia via dashboard resmi (C++ native).
#include "google.h"

#include <curl/curl.h>
#include <json-glib/json-glib.h>
#include <openssl/evp.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <random>
#include <sstream>

namespace lucifer {

namespace {

constexpr const char *DASHBOARD_VALKEY = "40db4045f2d8c572efe8c4a060605726";
constexpr const char *LOGIN_HOST = "https://login.growtopiagame.com";
constexpr const char *GAME_UA = "UbiServices_SDK_2022.Release.9_PC64_ansi_static";

const char *KLV_SECRETS[4] = {
    "198c4213effdbeb93ca64ea73c1f505f",
    "82a2e2940dd1b100f0d41d23b0bb6e4d",
    "c64f7f09cdd0c682e730d2f936f36ac2",
    "27d8da6190880ce95591215f2c9976a6",
};

std::string random_hex(size_t n_chars, bool upper = true) {
    static const char *hex_up = "0123456789ABCDEF";
    static const char *hex_lo = "0123456789abcdef";
    const char *tab = upper ? hex_up : hex_lo;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dist(0, 15);
    std::string out;
    out.reserve(n_chars);
    for (size_t i = 0; i < n_chars; ++i) {
        out.push_back(tab[dist(gen)]);
    }
    return out;
}

std::string random_mac() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dist(0, 255);
    char buf[18];
    uint8_t b0 = static_cast<uint8_t>((dist(gen) & 0xFE) | 0x02);
    std::snprintf(buf, sizeof(buf), "%02x:%02x:%02x:%02x:%02x:%02x",
                  b0, dist(gen), dist(gen), dist(gen), dist(gen), dist(gen));
    return std::string(buf);
}

std::string url_encode(const std::string &s) {
    static const char *hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(hex[(c >> 4) & 0x0F]);
            out.push_back(hex[c & 0x0F]);
        }
    }
    return out;
}

struct HttpResponse {
    long status = 0;
    std::string body;
    std::string location;
    std::unordered_map<std::string, std::string> cookies;
};

size_t write_cb(char *ptr, size_t size, size_t nmemb, void *userdata) {
    auto *buf = static_cast<std::string *>(userdata);
    size_t total = size * nmemb;
    buf->append(ptr, total);
    return total;
}

size_t header_cb(char *buffer, size_t size, size_t nitems, void *userdata) {
    auto *resp = static_cast<HttpResponse *>(userdata);
    size_t total = size * nitems;
    std::string line(buffer, total);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
        line.pop_back();
    }
    auto colon = line.find(':');
    if (colon == std::string::npos) return total;
    std::string key = line.substr(0, colon);
    std::string val = line.substr(colon + 1);
    while (!val.empty() && val.front() == ' ') val.erase(val.begin());
    std::string key_lo = key;
    std::transform(key_lo.begin(), key_lo.end(), key_lo.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (key_lo == "location") {
        resp->location = val;
    } else if (key_lo == "set-cookie") {
        auto semi = val.find(';');
        std::string kv = (semi == std::string::npos) ? val : val.substr(0, semi);
        auto eq = kv.find('=');
        if (eq != std::string::npos) {
            resp->cookies[kv.substr(0, eq)] = kv.substr(eq + 1);
        }
    }
    return total;
}

std::string format_cookie_header(const std::unordered_map<std::string, std::string> &cookies) {
    std::string out;
    for (const auto &kv : cookies) {
        if (!out.empty()) out += "; ";
        out += kv.first + "=" + kv.second;
    }
    return out;
}

bool http_request(const std::string &url,
                  const std::string *post_body,
                  const std::string &content_type,
                  const std::unordered_map<std::string, std::string> &cookies_in,
                  bool follow_redirects,
                  int timeout_sec,
                  HttpResponse &out,
                  std::string &err_out) {
    CURL *curl = curl_easy_init();
    if (!curl) {
        err_out = "curl_easy_init gagal";
        return false;
    }
    struct curl_slist *hdrs = nullptr;
    if (!content_type.empty()) {
        std::string ct = "Content-Type: " + content_type;
        hdrs = curl_slist_append(hdrs, ct.c_str());
    }
    std::string chdr = format_cookie_header(cookies_in);
    if (!chdr.empty()) {
        curl_easy_setopt(curl, CURLOPT_COOKIE, chdr.c_str());
    }
    if (hdrs) {
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    }
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, GAME_UA);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, static_cast<long>(timeout_sec));
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, follow_redirects ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &out);

    if (post_body != nullptr) {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_body->data());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(post_body->size()));
    }

    CURLcode rc = curl_easy_perform(curl);
    if (rc != CURLE_OK) {
        err_out = curl_easy_strerror(rc);
        if (hdrs) curl_slist_free_all(hdrs);
        curl_easy_cleanup(curl);
        return false;
    }
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &out.status);
    if (hdrs) curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);
    return true;
}

std::string extract_query_param(const std::string &url, const std::string &key) {
    auto qpos = url.find('?');
    if (qpos == std::string::npos) return "";
    std::string q = url.substr(qpos + 1);
    auto hpos = q.find('#');
    if (hpos != std::string::npos) q = q.substr(0, hpos);

    size_t pos = 0;
    while (pos < q.size()) {
        auto amp = q.find('&', pos);
        std::string part = (amp == std::string::npos) ? q.substr(pos) : q.substr(pos, amp - pos);
        auto eq = part.find('=');
        if (eq != std::string::npos && part.substr(0, eq) == key) {
            std::string raw = part.substr(eq + 1);
            char *dec = curl_unescape(raw.c_str(), static_cast<int>(raw.size()));
            std::string res = dec ? std::string(dec) : raw;
            if (dec) curl_free(dec);
            return res;
        }
        if (amp == std::string::npos) break;
        pos = amp + 1;
    }
    return "";
}

}  // namespace

std::string sha256_hex(const std::string &input) {
    uint8_t digest[EVP_MAX_MD_SIZE];
    unsigned int dlen = 0;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    if (!ctx) return "";
    EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(ctx, input.data(), input.size());
    EVP_DigestFinal_ex(ctx, digest, &dlen);
    EVP_MD_CTX_free(ctx);

    static const char *hex = "0123456789abcdef";
    std::string out;
    out.reserve(dlen * 2);
    for (unsigned int i = 0; i < dlen; ++i) {
        out.push_back(hex[(digest[i] >> 4) & 0x0F]);
        out.push_back(hex[digest[i] & 0x0F]);
    }
    return out;
}

std::string generate_klv(const std::string &game_version,
                         const std::string &hash_val,
                         const std::string &rid,
                         const std::string &protocol) {
    std::string combined =
        sha256_hex(game_version) + KLV_SECRETS[0] +
        sha256_hex(hash_val) + KLV_SECRETS[1] +
        sha256_hex(protocol) + KLV_SECRETS[2] +
        sha256_hex(rid) + KLV_SECRETS[3];
    return sha256_hex(combined);
}

std::string build_client_data(int protocol,
                              const std::string &version,
                              const std::string &meta,
                              const std::string &rid_in,
                              const std::string &mac_in,
                              const std::string &wk_in) {
    std::string rid = rid_in.empty() ? random_hex(32, true) : rid_in;
    std::string mac = mac_in.empty() ? random_mac() : mac_in;
    std::string wk = wk_in.empty() ? random_hex(32, true) : wk_in;
    std::string proto_s = std::to_string(protocol);
    std::string hash_val = "123456789";
    std::string klv = generate_klv(version, hash_val, rid, proto_s);

    std::ostringstream os;
    os << "tankIDName|\n"
       << "tankIDPass|\n"
       << "requestedName|\n"
       << "f|1\n"
       << "protocol|" << proto_s << "\n"
       << "game_version|" << version << "\n"
       << "fz|21905432\n"
       << "cbits|0\n"
       << "player_age|20\n"
       << "GDPR|2\n"
       << "FCMToken|\n"
       << "category|_-5100\n"
       << "totalPlaytime|0\n"
       << "klv|" << klv << "\n"
       << "hash2|-716928004\n"
       << "meta|" << meta << "\n"
       << "fhash|-716928004\n"
       << "rid|" << rid << "\n"
       << "platformID|3,1,1\n"
       << "deviceVersion|29\n"
       << "country|us\n"
       << "hash|" << hash_val << "\n"
       << "mac|" << mac << "\n"
       << "wk|" << wk << "\n"
       << "zf|-1623530258\n"
       << "lmode|1";
    return os.str();
}

std::string fetch_server_meta(int timeout_sec) {
    HttpResponse resp;
    std::string err;
    std::string body = "version=5.58&platform=3&protocol=225";
    const char *urls[2] = {
        "https://www.growtopia1.com/growtopia/server_data.php",
        "https://www.growtopia2.com/growtopia/server_data.php",
    };
    for (const char *u : urls) {
        resp = HttpResponse{};
        if (http_request(u, &body, "application/x-www-form-urlencoded", {}, true, timeout_sec, resp, err) &&
            resp.status == 200) {
            std::istringstream iss(resp.body);
            std::string line;
            while (std::getline(iss, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.rfind("meta|", 0) == 0) {
                    return line.substr(5);
                }
            }
        }
    }
    return "";
}

GoogleDashboardSession create_google_dashboard_session(int protocol,
                                                       const std::string &version,
                                                       int timeout_sec) {
    GoogleDashboardSession res;
    std::string meta = fetch_server_meta(timeout_sec);
    std::string cd = build_client_data(protocol, version, meta);
    std::string encoded = url_encode(cd);

    HttpResponse dash;
    std::string err;
    std::string dash_url = std::string(LOGIN_HOST) + "/player/login/dashboard?valKey=" + DASHBOARD_VALKEY;
    if (!http_request(dash_url, &encoded, "application/x-www-form-urlencoded", {}, true, timeout_sec, dash, err)) {
        res.error = "dashboard request gagal: " + err;
        return res;
    }

    const std::string needle = "https://login.growtopiagame.com/google/redirect?";
    auto pos = dash.body.find(needle);
    if (pos == std::string::npos) {
        res.error = "tautan /google/redirect tidak ditemukan di dashboard (HTTP " +
                    std::to_string(dash.status) + ", body=" + dash.body.substr(0, 180) + ")";
        return res;
    }
    auto end = dash.body.find_first_of("\"'<> \t\r\n", pos);
    std::string redir_url = (end == std::string::npos) ? dash.body.substr(pos) : dash.body.substr(pos, end - pos);

    HttpResponse r2;
    if (!http_request(redir_url, nullptr, "", dash.cookies, false, timeout_sec, r2, err)) {
        res.error = "GET /google/redirect gagal: " + err;
        return res;
    }
    for (const auto &kv : r2.cookies) {
        dash.cookies[kv.first] = kv.second;
    }
    if (r2.status < 300 || r2.status >= 400 || r2.location.find("accounts.google.com") == std::string::npos) {
        res.error = "/google/redirect tidak mengarahkan ke Google (HTTP " + std::to_string(r2.status) + ")";
        return res;
    }

    res.ok = true;
    res.oauth_url = r2.location;
    res.state = extract_query_param(r2.location, "state");
    res.cookies = std::move(dash.cookies);
    return res;
}

GoogleTokenResult exchange_google_code(
    const std::string &code,
    const std::string &state,
    const std::unordered_map<std::string, std::string> &cookies,
    int timeout_sec) {
    GoogleTokenResult res;
    if (code.empty()) {
        res.message = "code kosong";
        return res;
    }
    std::string cb_url = std::string(LOGIN_HOST) + "/google/callback?code=" + url_encode(code);
    if (!state.empty()) {
        cb_url += "&state=" + url_encode(state);
    }

    HttpResponse r;
    std::string err;
    if (!http_request(cb_url, nullptr, "", cookies, true, timeout_sec, r, err)) {
        res.message = "gagal hubungi /google/callback: " + err;
        return res;
    }
    res.raw = r.body.substr(0, 300);

    JsonParser *parser = json_parser_new();
    GError *gerr = nullptr;
    if (!json_parser_load_from_data(parser, r.body.data(), static_cast<gssize>(r.body.size()), &gerr)) {
        res.message = "balasan bukan JSON (HTTP " + std::to_string(r.status) + ")";
        if (gerr) g_error_free(gerr);
        g_object_unref(parser);
        return res;
    }

    JsonNode *root = json_parser_get_root(parser);
    if (root && JSON_NODE_HOLDS_OBJECT(root)) {
        JsonObject *obj = json_node_get_object(root);
        const char *st = json_object_has_member(obj, "status") ? json_object_get_string_member(obj, "status") : "";
        const char *tok = json_object_has_member(obj, "token") ? json_object_get_string_member(obj, "token") : "";
        const char *msg = json_object_has_member(obj, "message") ? json_object_get_string_member(obj, "message") : "";
        if (st && std::string(st) == "success" && tok && tok[0] != '\0') {
            res.ok = true;
            res.token = tok;
            res.message = (msg && msg[0]) ? msg : "login Google berhasil";
        } else {
            res.message = (msg && msg[0]) ? msg : "server tidak memberi token";
        }
    } else {
        res.message = "JSON tidak valid";
    }
    g_object_unref(parser);
    return res;
}

}  // namespace lucifer
