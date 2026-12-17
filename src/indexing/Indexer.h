//
// Created by arisu on 15/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_INDEXER_H
#define SEMANTIC_CODE_RESEARCH_INDEXER_H

#include "embedding/IEmbedder.h"
#include "parsing/ChunkerRegistry.h"
#include "vectordb/IVectorStore.h"

#include <filesystem>

#include "infrastructure/ServiceManager.h"


class Indexer {
public:
    Indexer(
        IEmbedder &embedder,
        ChunkerRegistry &registry,
        IVectorStore &vector_store,
        ServiceManager &service_manager,
        ServiceSpecs &embedder_specs
        );
    ~Indexer() = default;

    void index_project(const std::filesystem::path &root);

private:
    IEmbedder &embedder_;
    ChunkerRegistry &registry_;
    IVectorStore &vector_store_;
    ServiceManager &service_manager_;
    ServiceSpecs &embedder_specs_;

    std::vector<Chunk> pending_;

    void flush();
};


#endif //SEMANTIC_CODE_RESEARCH_INDEXER_H