
#include <httplib.h>
#include <cstdlib>
#include <iostream>
#include <string>

int main() {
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

    const char* env_port = std::getenv("PORT");
    int port = env_port ? std::stoi(env_port) : 10000;

    std::cout << "UtaNexa Spirit AI running on port "
              << port << std::endl;

    if (!server.listen("0.0.0.0", port)) {
        std::cerr << "Spirit AI server failed to start!"
                  << std::endl;
        return 1;
    }

    return 0;
}
