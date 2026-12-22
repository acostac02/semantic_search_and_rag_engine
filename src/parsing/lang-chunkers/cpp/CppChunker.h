//
// Created by arisu on 14/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_CHUNKER_H
#define SEMANTIC_CODE_RESEARCH_CHUNKER_H
#include <string>
#include <vector>
#include <filesystem>

#include "../../chunk.h"
#include "../../ts_wrapper.h"
#include "../../IChunker.h"


class CppChunker final : public IChunker{
public:
    explicit CppChunker(const TSLanguage *language); //build and save the parser
    std::vector<Chunk> getChunks(const std::filesystem::path &path, const std::string &content) override;

private:
    ParserPtr parser_;
};


#endif //SEMANTIC_CODE_RESEARCH_CHUNKER_H