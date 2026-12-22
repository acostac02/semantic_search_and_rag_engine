//
// Created by arisu on 15/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_JAVACHUNKER_H
#define SEMANTIC_CODE_RESEARCH_JAVACHUNKER_H

#include "../../IChunker.h"
#include "parsing/ts_wrapper.h"
#include "tree_sitter/api.h"

class JavaChunker final : public IChunker{

public:
    explicit JavaChunker(const TSLanguage *language);
    std::vector<Chunk> getChunks(const std::filesystem::path &path, const std::string &content) override;

private:
    ParserPtr parser_;
};

#endif //SEMANTIC_CODE_RESEARCH_JAVACHUNKER_H