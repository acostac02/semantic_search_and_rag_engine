cmake_minimum_required(VERSION 4.0)
project(semantic_code_research LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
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

FetchContent_Declare(
        httplib
        GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
        GIT_TAG v0.70.0
)

FetchContent_Declare(
        json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)

FetchContent_MakeAvailable(tree-sitter tree-sitter-cpp httplib json)

add_library(tree-sitter-cpp STATIC
        ${tree-sitter-cpp_SOURCE_DIR}/src/parser.c
        ${tree-sitter-cpp_SOURCE_DIR}/src/scanner.c
)
target_include_directories(tree-sitter-cpp PUBLIC
        ${tree-sitter-cpp_SOURCE_DIR}/src
)


add_executable(${PROJECT_NAME} main.cpp
        src/parsing/lang-chunkers/cpp/CppChunker.cpp
        src/parsing/lang-chunkers/cpp/CppChunker.h
        src/parsing/chunk.h
        src/parsing/ts_wrapper.h
        src/files/file_methods.h
        src/files/file_methods.cpp
        src/indexing/Indexer.cpp
        src/indexing/Indexer.h
        src/parsing/IChunker.h
        src/parsing/ChunkerRegistry.cpp
        src/parsing/ChunkerRegistry.h
        src/parsing/lang-chunkers/java/JavaChunker.cpp
        src/parsing/lang-chunkers/java/JavaChunker.h
        src/embedding/QwenEmbedder.cpp
        src/embedding/QwenEmbedder.h
        src/embedding/IEmbedder.h
        src/vectordb/IVectorStore.cpp
        src/vectordb/IVectorStore.h
        src/vectordb/QdrantStore.cpp
        src/vectordb/QdrantStore.h
        src/infrastructure/ServiceManager.cpp
        src/infrastructure/ServiceManager.h
        src/infrastructure/ScopedService.h
        src/infrastructure/ScopedService.cpp
        src/search/CodeSearcher.cpp
        src/search/CodeSearcher.h
        src/llm/ILlm.h
        src/llm/OllamaLlm.cpp
        src/llm/OllamaLlm.h
        src/llm/prompt_builder.h
        src/common/errors.h
        src/llm/prompt_builder.cpp
        src/testing/retrieval-metrics.h
)

if (WIN32)
    target_compile_definitions(semantic_code_research PRIVATE _WIN32_WINNT=0x0A00)
endif()

target_include_directories(${PROJECT_NAME} PRIVATE src)

target_link_libraries(${PROJECT_NAME} PRIVATE tree-sitter tree-sitter-cpp httplib::httplib
        nlohmann_json::nlohmann_json)
