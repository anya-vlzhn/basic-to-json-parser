cmake_minimum_required(VERSION 3.14)

cmake_policy(SET CMP0135 NEW)
project(JsonFetchProject CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)

FetchContent_MakeAvailable(json)

add_executable(my_json_program main.cpp)

target_link_libraries(my_json_program PRIVATE nlohmann_json::nlohmann_json)