

#pragma once

#include <curl/curl.h>

#include <cstdlib>
#include <string>
#include <cctype>
#include <algorithm>

namespace spirit_auth {

struct AuthResult {
    bool authenticated = false;
    long http_status = 0;
    std::string user_json;
    std::string error;
};

inline size_t write_callback(
    char* data,
    size_t size,
    size_t count,
    void* userdata
) {
    const size_t bytes = size * count;
    auto* output = static_cast<std::string*>(userdata);

    constexpr size_t MAX_RESPONSE = 1024 * 1024;

    if (output->size() + bytes > MAX_RESPONSE) {
        return 0;
    }

    output->append(data, bytes);
    return bytes;
}

inline bool valid_session_token(const std::string& token) {
    if (token.empty() || token.size() > 4096) {
        return false;
    }

    return std::all_of(
        token.begin(),
        token.end(),
        [](unsigned char c) {
            return std::isalnum(c) ||
                   c == '-' || c == '_' ||
                   c == '.' || c == '~';
        }
    );
}

inline AuthResult verify_session(const std::string& session_token) {
    AuthResult result;

    if (!valid_session_token(session_token)) {
        result.error = "Invalid session token";
        return result;
    }

    const char* configured_url = std::getenv("UTANEXA_AUTH_URL");

    const std::string auth_url =
        (configured_url && *configured_url)
        ? configured_url
        : "https://usanex-backendapps.onrender.com/api/auth/me";

    CURL* curl = curl_easy_init();

    if (!curl) {
        result.error = "HTTP client initialization failed";
        return result;
    }

    std::string response;

    const std::string cookie_header =
        "Cookie: usanex_session=" + session_token;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(
        headers,
        cookie_header.c_str()
    );

    curl_easy_setopt(curl, CURLOPT_URL, auth_url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);

    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);

    const CURLcode code = curl_easy_perform(curl);

    if (code == CURLE_OK) {
        curl_easy_getinfo(
            curl,
            CURLINFO_RESPONSE_CODE,
            &result.http_status
        );

        if (result.http_status == 200) {
            result.authenticated = true;
            result.user_json = response;
        } else if (result.http_status == 401 ||
                   result.http_status == 403) {
            result.error = "UtaNexa session is not valid";
        } else {
            result.error = "UtaNexa authentication service error";
        }
    } else {
        result.error = curl_easy_strerror(code);
    }

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    return result;
}

} // namespace spirit_auth
