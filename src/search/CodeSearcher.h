//
// Created by arisu on 19/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_CODESEARCHER_H
#define SEMANTIC_CODE_RESEARCH_CODESEARCHER_H
#include <string>
#include <vector>

#include "embedding/QwenEmbedder.h"
#include "infrastructure/ServiceManager.h"
#include "vectordb/IVectorStore.h"
#include "vectordb/QdrantStore.h"

class CodeSearcher {
public:
    CodeSearcher(IEmbedder &embedder, IVectorStore &vector_store);
    std::vector<SearchResult> search(const std::string &query, int limit = 5) const;

private:
    IEmbedder &embedder_;
    IVectorStore &vector_store_;
};


#endif //SEMANTIC_CODE_RESEARCH_CODESEARCHER_H