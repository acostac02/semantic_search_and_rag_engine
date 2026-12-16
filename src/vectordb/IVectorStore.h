//
// Created by arisu on 16/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_IVECTORSTORE_H
#define SEMANTIC_CODE_RESEARCH_IVECTORSTORE_H
#include <vector>

#include "parsing/chunk.h"


class IVectorStore {

public:
    virtual ~IVectorStore() = default;
    virtual void ensure_collection(size_t dim) = 0;
    virtual void upsert(const std::vector<Chunk>& chunks,
                        const std::vector<std::vector<float>>& vectors) = 0;
};


#endif //SEMANTIC_CODE_RESEARCH_IVECTORSTORE_H