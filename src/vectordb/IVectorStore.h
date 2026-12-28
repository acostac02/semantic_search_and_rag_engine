//
// Created by arisu on 16/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_IVECTORSTORE_H
#define SEMANTIC_CODE_RESEARCH_IVECTORSTORE_H
#include <vector>
#include <cstdint>

#include "parsing/chunk.h"

struct SearchResult {
    Chunk chunk;
    float score;
};

class IVectorStore {

public:
    virtual ~IVectorStore() = default;
    virtual void ensure_collection(size_t dim) = 0;
    virtual void upsert(const std::vector<Chunk>& chunks,
                        const std::vector<std::vector<float>>& vectors) = 0;
    virtual std::vector<SearchResult> search(const std::vector<float> &query_vector, size_t limit) = 0;
    virtual std::vector<uint64_t> get_chunk_ids() = 0;
    virtual void clear_collection() = 0;
};


#endif //SEMANTIC_CODE_RESEARCH_IVECTORSTORE_H