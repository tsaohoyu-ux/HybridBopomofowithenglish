cmake_minimum_required(VERSION 3.16)
project(HybridBopomofoCore VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 編譯為跨平台動態連結庫 (macOS 為 .dylib，Windows 為 .dll)
add_library(bopomofo_core SHARED EngineCore.cpp)

# 編譯終端機測試執行檔
add_executable(ime_cli_test main_cli.cpp)
target_link_libraries(ime_cli_test PRIVATE bopomofo_core)
