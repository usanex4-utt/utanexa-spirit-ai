
cmake_minimum_required(VERSION 3.20)

project(UtaNexaSpiritAI VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
)

FetchContent_MakeAvailable(json)

FetchContent_Declare(
    httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG v0.18.3
)

FetchContent_MakeAvailable(httplib)

find_package(CURL REQUIRED)

add_executable(spirit-api
    src/main.cpp
)

target_link_libraries(spirit-api PRIVATE
    httplib::httplib
    CURL::libcurl
    nlohmann_json::nlohmann_json
)

install(TARGETS spirit-api RUNTIME DESTINATION bin)
