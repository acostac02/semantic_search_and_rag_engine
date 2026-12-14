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
