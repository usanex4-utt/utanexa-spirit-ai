
#include <httplib.h>
#include <curl/curl.h>
#include "auth.h"
#include <nlohmann/json.hpp>

#include <cstdlib>
#include <iostream>
#include <string>
#include <stdexcept>

static size_t discard_response(
    void* data, size_t size, size_t count, void* userdata
) {
    return size * count;
}

int main() {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        std::cerr << "CURL initialization failed!" << std::endl;
        return 1;
    }

    httplib::Server server;

    server.Get("/", [](const httplib::Request& req,
                       httplib::Response& res) {
        res.set_content(
            R"({"success":true,"app":"UtaNexa Spirit AI","status":"online"})",
            "application/json"
        );
    });

    server.Get("/health", [](const httplib::Request& req,
                             httplib::Response& res) {
        res.set_content(
            R"({"success":true,"service":"spirit-api","status":"healthy","version":"1.0.0"})",
            "application/json"
        );
    });

    // UtaNexa session verification
    server.Get("/auth/verify", [](const httplib::Request& req,
                                  httplib::Response& res) {
        std::string cookie_header = req.get_header_value("Cookie");
        std::string session_token;

        size_t start = 0;

        while (start < cookie_header.size()) {
            size_t end = cookie_header.find(';', start);

            if (end == std::string::npos) {
                end = cookie_header.size();
            }

            std::string item = cookie_header.substr(start, end - start);

            while (!item.empty() && item.front() == ' ') {
                item.erase(item.begin());
            }

            const std::string prefix = "usanex_session=";

            if (item.rfind(prefix, 0) == 0) {
                session_token = item.substr(prefix.size());
                break;
            }

            start = end + 1;
        }

        if (session_token.empty()) {
            res.status = 401;
            res.set_content(
                R"({"success":false,"error":"session_missing"})",
                "application/json"
            );
            return;
        }

        auto auth = spirit_auth::verify_session(session_token);

        if (!auth.authenticated) {
            res.status = 401;
            res.set_content(
                R"({"success":false,"error":"authentication_failed"})",
                "application/json"
            );
            return;
        }

        try {
            auto body = nlohmann::json::parse(auth.user_json);

            if (!body.value("success", false) ||
                !body.contains("user") ||
                !body["user"].is_object() ||
                !body["user"].contains("user_id") ||
                !body["user"]["user_id"].is_string()) {
                throw std::runtime_error("Invalid auth response");
            }

            nlohmann::json output = {
                {"success", true},
                {"authenticated", true},
                {"user_id", body["user"]["user_id"]}
            };

            res.set_content(output.dump(), "application/json");

        } catch (...) {
            res.status = 502;
            res.set_content(
                R"({"success":false,"error":"invalid_auth_response"})",
                "application/json"
            );
        }
    });

    // Supabase database health check
    server.Get("/db-health", [](const httplib::Request& req,
                                httplib::Response& res) {
        const char* url_env = std::getenv("SUPABASE_URL");
        const char* key_env = std::getenv("SUPABASE_SECRET_KEY");

        if (!url_env || !key_env ||
            std::string(url_env).empty() ||
            std::string(key_env).empty()) {
            res.status = 503;
            res.set_content(
                R"({"success":false,"database":"not_configured"})",
                "application/json"
            );
            return;
        }

        std::string base_url(url_env);

        while (!base_url.empty() && base_url.back() == '/') {
            base_url.pop_back();
        }

        std::string request_url =
            base_url + "/rest/v1/spirit_profiles?select=id&limit=1";

        CURL* curl = curl_easy_init();

        if (!curl) {
            res.status = 503;
            res.set_content(
                R"({"success":false,"database":"connection_error"})",
                "application/json"
            );
            return;
        }

        struct curl_slist* headers = nullptr;
        std::string api_key_header =
            "apikey: " + std::string(key_env);

        headers = curl_slist_append(
            headers, api_key_header.c_str()
        );

        if (!headers) {
            curl_easy_cleanup(curl);
            res.status = 503;
            res.set_content(
                R"({"success":false,"database":"connection_error"})",
                "application/json"
            );
            return;
        }

        curl_easy_setopt(curl, CURLOPT_URL, request_url.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discard_response);

        CURLcode result = curl_easy_perform(curl);

        long http_status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_status);

        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);

        if (result == CURLE_OK &&
            http_status >= 200 && http_status < 300) {
            res.set_content(
                R"({"success":true,"database":"connected"})",
                "application/json"
            );
        } else {
            res.status = 503;
            res.set_content(
                R"({"success":false,"database":"connection_failed"})",
                "application/json"
            );
        }
    });

    const char* env_port = std::getenv("PORT");
    int port = env_port ? std::stoi(env_port) : 10000;

    std::cout << "UtaNexa Spirit AI running on port "
              << port << std::endl;

    if (!server.listen("0.0.0.0", port)) {
        std::cerr << "Spirit AI server failed to start!"
                  << std::endl;
        curl_global_cleanup();
        return 1;
    }

    curl_global_cleanup();
    return 0;
}
