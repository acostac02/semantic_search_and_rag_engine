#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

enum class ChunkKind : std::uint8_t {
    Function,
    Declaration,
    Class,
    FileHeader
};

inline std::string_view to_string(const ChunkKind k) {
    switch (k) {
        case ChunkKind::Function:    return "function";
        case ChunkKind::Declaration: return "declaration";
        case ChunkKind::Class:       return "class";
    }
    return "unknown";
}

inline ChunkKind chunk_kind_from_string(const std::string_view s) {
    if (s == "function")    return ChunkKind::Function;
    if (s == "declaration") return ChunkKind::Declaration;
    if (s == "class")       return ChunkKind::Class;
    throw std::invalid_argument("Unknown chunk kind: " + std::string(s));
}

/**
 * Represent a single chunk.
 * The "kind" field specifies if the chunk is a function, declaration, class or Header (see ChunkKind enum class).
 */
struct Chunk {
    std::filesystem::path file_path;
    ChunkKind kind;
    std::string name;
    std::string qualified_name;
    std::uint32_t start_byte;
    std::uint32_t end_byte;
    std::uint32_t start_line;
    std::uint32_t end_line;
    std::string text;
};
