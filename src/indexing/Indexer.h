//
// Created by arisu on 15/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_INDEXER_H
#define SEMANTIC_CODE_RESEARCH_INDEXER_H

#include "embedding/IEmbedder.h"
#include "parsing/ChunkerRegistry.h"
#include "vectordb/IVectorStore.h"

#include <filesystem>

enum class IndexMode{
    SingleVector,
    NamedVectors
};

class Indexer {
public:
    Indexer(
        IEmbedder &embedder,
        ChunkerRegistry &registry,
        IVectorStore &vector_store,
        IndexMode &index_mode
        );
    ~Indexer() = default;

    void index_project(const std::filesystem::path &root, bool clear_collection = false);

private:
    IEmbedder &embedder_;
    ChunkerRegistry &registry_;
    IVectorStore &vector_store_;
    IndexMode index_mode_;

    std::vector<Chunk> pending_;

    void flush();
    void flush_single();
    void flush_named();
};


#endif //SEMANTIC_CODE_RESEARCH_INDEXER_H