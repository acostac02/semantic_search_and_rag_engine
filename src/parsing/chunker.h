//
// Created by arisu on 14/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_CHUNKER_H
#define SEMANTIC_CODE_RESEARCH_CHUNKER_H
#include <string>
#include <vector>
#include <filesystem>

#include "chunk.hpp"
#include "ts_wrapper.hpp"


class Chunker {
public:
    explicit Chunker(const TSLanguage *language); //build and save the parser
    std::vector<Chunk> getChunks(const std::filesystem::path &path, std::string &content);

private:
    ParserPtr parser;
};


#endif //SEMANTIC_CODE_RESEARCH_CHUNKER_H