cmake_minimum_required(VERSION 3.16)
project(mydb LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(mydb
    src/main.cpp
    src/parser.cpp
    src/storage.cpp
    src/sql_token.cpp
    src/sql_parse.cpp
    src/exec.cpp
    src/heap.cpp
    src/bpt.cpp
)

target_include_directories(mydb PRIVATE ${CMAKE_SOURCE_DIR}/include)

# Nice warnings
if (MSVC)
  target_compile_options(mydb PRIVATE /W4 /permissive-)
else()
  target_compile_options(mydb PRIVATE -Wall -Wextra -Wpedantic)
endif()