cmake_minimum_required(VERSION 3.20)
project(conveyor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_ASAN "Enable AddressSanitizer" ON)

find_package(logalter CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(tomlplusplus CONFIG REQUIRED)
find_package(LibArchive REQUIRED)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
find_package(nlohmann_json 3.12.0 REQUIRED)

add_executable(conveyor
    src/main.cc
)

target_include_directories(conveyor PRIVATE include)

target_link_libraries(conveyor PRIVATE
    logalter::logalter
    fmt::fmt
    tomlplusplus::tomlplusplus
    LibArchive::LibArchive
    OpenSSL::Crypto
   nlohmann_json::nlohmann_json
)

target_compile_options(conveyor PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -fsanitize=address
         -fno-omit-frame-pointer
         -g
)

target_link_options(conveyor PRIVATE
      -fsanitize=address
  )
