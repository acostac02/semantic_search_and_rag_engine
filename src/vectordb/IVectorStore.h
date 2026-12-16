//
// Created by arisu on 16/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_IVECTORSTORE_H
#define SEMANTIC_CODE_RESEARCH_IVECTORSTORE_H
#include <vector>

#include "parsing/chunk.h"


class IVectorStore {

public:
    void upsert(std::vector<Chunk> &pending_, std::vector<std::vector<float>>);
};


#endif //SEMANTIC_CODE_RESEARCH_IVECTORSTORE_H