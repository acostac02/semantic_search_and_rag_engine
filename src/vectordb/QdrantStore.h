//
// Created by arisu on 16/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_QDRANTSTORAGE_H
#define SEMANTIC_CODE_RESEARCH_QDRANTSTORAGE_H
#include <httplib.h>

#include "IVectorStore.h"

#include "parsing/chunk.h"

#include <vector>
#include <cstdint>
#include <string>

struct Qdrant_config {
    std::string host = "127.0.0.1";
    int port = 6333;
    std::string collection;
    int timeout_s = 30;
};

class QdrantStore final : public IVectorStore {
public:
    explicit QdrantStore(const Qdrant_config& conf);
    void ensure_collection(size_t dim) override;
    void upsert(const std::vector<Chunk>& chunks,
                const std::vector<std::vector<float>>& vectors) override;
    std::vector<SearchResult> search(const std::vector<float> &query_vector, size_t limit) override;
    std::vector<uint64_t> get_chunk_ids() override;
    void clear_collection() override;

private:
    Qdrant_config conf_;
    httplib::Client client_;
};


#endif //SEMANTIC_CODE_RESEARCH_QDRANTSTORAGE_H