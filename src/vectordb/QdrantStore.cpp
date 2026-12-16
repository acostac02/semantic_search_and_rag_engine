//
// Created by arisu on 16/12/2026.
//

#include "QdrantStore.h"

#include <httplib.h>
#include <nlohmann/json.hpp>

QdrantStore::QdrantStore(const Qdrant_config &config) :
conf_(config), client_(conf_.host, conf_.port){
    client_.set_keep_alive(true);
    client_.set_read_timeout(conf_.timeout_s, 0);
    client_.set_write_timeout(conf_.timeout_s, 0);
}

/**
 * @brief Ensure if a collection exists, create if not.
 * Check that the specified collection name, if exists, have the correct embedding dimension
 * and the correct distance type.
 * The existence is verified by checking if the response is 404, the collection is created
 * with the parameters specified in the class configuration.
 * @param dim
 */
void QdrantStore::ensure_collection(size_t dim) {
    const std::string path = "/collections/"+conf_.collection;
    auto res = client_.Get(path);

    if (!res) {
        throw std::runtime_error("Qdrant unreachable: " + httplib::to_string(res.error()));
    }

    if (res->status == 404) { //not found, create the collection

        nlohmann::json body = {{"vectors", {{"size", dim}, {"distance", "Cosine"}}}};
        auto r = client_.Put(path, body.dump(), "application/json");

        if (!r || r->status != 200) {
            throw std::runtime_error("Cannot create collection: " + (r ? r->body : httplib::to_string(r.error())));
            return;
        }
    }

    if (res->status != 200) {
        throw std::runtime_error("Qdrant HTTP status: " + std::to_string(res->status) + ": " + res->body);
    }

    const auto j = nlohmann::json::parse(res->body);
    const auto& vectors = j.at("result").at("config").at("params").at("vectors");
    const auto& distance = vectors.at("distance");

    if (!vectors.contains("size"))
        throw std::runtime_error("Collection uses named vectors, unsupported by this code");

    const size_t existing = vectors.at("size").get<size_t>();
    if (existing != dim) {
        throw std::runtime_error("Collection has dim " + std::to_string(existing) +
                                 " but embedder produces " + std::to_string(dim));
    }

    if (distance.get<std::string>() != "Cosine") {
        throw std::runtime_error("Collection uses distance " + distance.get<std::string>() +
                                 ", expected Cosine");
    }
}


void QdrantStore::upsert(const std::vector<Chunk> &chunks, const std::vector<std::vector<float> > &vectors) {

}





