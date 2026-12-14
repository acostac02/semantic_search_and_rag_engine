cmake_minimum_required(VERSION 4.0)
project(semantic_code_research LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

include(FetchContent)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
        tree-sitter
        GIT_REPOSITORY https://github.com/tree-sitter/tree-sitter.git
        GIT_TAG        v0.27.3
        GIT_SHALLOW    TRUE
)

FetchContent_Declare(
        tree-sitter-cpp
        GIT_REPOSITORY https://github.com/tree-sitter/tree-sitter-cpp.git
        GIT_TAG        v0.23.4
        GIT_SHALLOW    TRUE
        SOURCE_SUBDIR non-esiste
)

FetchContent_MakeAvailable(tree-sitter tree-sitter-cpp)

add_library(tree-sitter-cpp STATIC
        ${tree-sitter-cpp_SOURCE_DIR}/src/parser.c
        ${tree-sitter-cpp_SOURCE_DIR}/src/scanner.c
)
target_include_directories(tree-sitter-cpp PUBLIC
        ${tree-sitter-cpp_SOURCE_DIR}/src
)


add_executable(${PROJECT_NAME} main.cpp
        src/parsing/chunker.cpp
        src/parsing/chunker.h
        src/parsing/chunk.hpp
        src/parsing/ts_wrapper.hpp
        src/io/file_operations.hpp
)

target_include_directories(${PROJECT_NAME} PRIVATE src)

target_link_libraries(${PROJECT_NAME} PRIVATE tree-sitter tree-sitter-cpp)
