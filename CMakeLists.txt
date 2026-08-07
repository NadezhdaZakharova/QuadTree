cmake_minimum_required(VERSION 3.14)
project(quadtree_compress LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(quadtree_compress main.cpp)

if(MSVC)
    target_compile_options(quadtree_compress PRIVATE /W4)
else()
    target_compile_options(quadtree_compress PRIVATE -Wall -Wextra -O2)
endif()
