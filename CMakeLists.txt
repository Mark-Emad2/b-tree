cmake_minimum_required(VERSION 3.30)
project(b_tree)

set(CMAKE_CXX_STANDARD 20)

add_executable(b_tree main.cpp
        FileManager.cpp
        Insert.cpp
        Search.cpp
)
