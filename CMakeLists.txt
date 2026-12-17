cmake_minimum_required(VERSION 3.16)
project(order_book LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(v0 v0.cpp
        order_book.hpp
        naive_book.hpp)

target_compile_options(v0 PRIVATE -Wall -Wextra -Wpedantic -g -fsanitize=address,undefined)
target_link_options(v0 PRIVATE -fsanitize=address,undefined)