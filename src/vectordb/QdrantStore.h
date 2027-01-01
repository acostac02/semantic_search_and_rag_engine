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
#include <optional>
#include <nlohmann/json.hpp>

struct Qdrant_config {
    std::string host = "127.0.0.1";
    int port = 6333;
    std::string collection;
    int timeout_s = 30;
};

class QdrantStore final : public IVectorStore {
public:
    explicit QdrantStore(const Qdrant_config& conf);
    bool collection_exists(const std::string &coll_name) override;
    void ensure_collection(size_t dim) override;
    void ensure_collection_multivector(const std::string &v1_name, const std::string &v2_name, size_t dim) override;

    void upsert(const std::vector<Chunk>& chunks,
                const std::vector<std::vector<float>>& vectors) override;

    virtual void upsert_multivector(const std::vector<Chunk>& chunks,
                                    const std::vector<NamedVectors>& named_vectors)  override;

    std::vector<SearchResult> search(const std::vector<float> &query_vector, size_t limit) override;
    std::vector<uint64_t> get_chunk_ids() override;
    void clear_collection() override;

private:
    Qdrant_config conf_;
    httplib::Client client_;

    std::optional<nlohmann::json> get_vectors_config();
    void create_collection(const nlohmann::json& vectors);
    static void check_vector(const nlohmann::json& params, size_t dim);

    static nlohmann::json make_point(const Chunk& c, nlohmann::json vector);
    void put_points(const nlohmann::json& body);

    template <typename RequestFn>
    httplib::Response execute_with_retry(RequestFn&& request_fn, bool allow_404 = false);
};


#endif //SEMANTIC_CODE_RESEARCH_QDRANTSTORAGE_H