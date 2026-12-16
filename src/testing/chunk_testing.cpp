//
// Created by arisu on 16/12/2026.
//
#include "chunk_testing.h"

#include <string>
#include <vector>
#include <filesystem>
#include <iostream>

#include "parsing/ChunkerRegistry.h"
#include "parsing/lang_chunkers/cpp/CppChunker.h"
#include "files/file_methods.h"
#include <tree_sitter/api.h>

extern "C" const TSLanguage *tree_sitter_cpp();


void test() {
    ChunkerRegistry registry;

    std::vector<std::string> ext = {".h",".cpp",".hpp"};

    registry.register_language({".cpp", ".hpp", ".h", ".cc"},
        [] { return std::make_unique<CppChunker>(tree_sitter_cpp()); });

    std::filesystem::path path = "C:/Users/arisu/CLionProjects/semantic_code_research/src/testing/test.cpp";
    std::cout << std::filesystem::current_path() << std::endl;
    std::cout << std::filesystem::absolute(path) << std::endl;
    if (!registry.is_supported(path.extension())) {
        std::cout << "No supported language found in registry!" << std::endl;
        return;
    }

    IChunker *chunker = registry.get_chunker(path.extension());
    if (!chunker) {
        std::cout << "Extension not supported!" << std::endl;
        return;
    }

    const std::string content = read_file(path);
    const auto chunks = chunker->getChunks(path, content);

    std::cout << "chunks: " << chunks.size() << "\n";
    for (const auto& c : chunks) {
        std::cout << "=== " << c.qualified_name
                  << "  righe " << c.start_line << "-" << c.end_line << " ===\n"
                  << c.text << "\n\n";
    }
}
