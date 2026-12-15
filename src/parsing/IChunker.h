//
// Created by arisu on 15/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_ICHUNKER_H
#define SEMANTIC_CODE_RESEARCH_ICHUNKER_H

#include <vector>

#include "chunk.h"


class IChunker {
    public:
    virtual ~IChunker() = default;
    virtual std::vector<Chunk> getChunks(const std::filesystem::path& path, const std::string &content) = 0;
};


#endif //SEMANTIC_CODE_RESEARCH_ICHUNKER_H