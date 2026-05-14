cmake_minimum_required(VERSION 3.16)

project(market_anomalies_handler LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(market_anomalies_handler
    src/main.cpp
    src/order_book.cpp
    src/venue_policy.cpp
    src/instrument_state_engine.cpp
    src/replay_harness.cpp
)

target_include_directories(market_anomalies_handler
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(market_anomalies_handler
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
)