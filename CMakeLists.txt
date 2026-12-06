cmake_minimum_required(VERSION 3.20)
project(conveyor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(logalter CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(tomlplusplus CONFIG REQUIRED)

add_executable(conveyor
    src/main.cc
    src/backup.cc
)


target_include_directories(conveyor PRIVATE include)

target_link_libraries(conveyor PRIVATE
    logalter::logalter
    fmt::fmt
    tomlplusplus::tomlplusplus
)

target_compile_options(conveyor PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)
