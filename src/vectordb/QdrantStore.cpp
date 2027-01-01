//
// Created by arisu on 16/12/2026.
//

#include "QdrantStore.h"

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <iostream>
#include <cstdint>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <stdexcept>
#include <utility>

namespace {
    const int max_retry = 3;
    int delay_ms = 200;
}

QdrantStore::QdrantStore(const Qdrant_config &config) : conf_(config), client_(conf_.host, conf_.port) {
    client_.set_keep_alive(true);
    client_.set_read_timeout(conf_.timeout_s, 0);
    client_.set_write_timeout(conf_.timeout_s, 0);
}

/// pvt, get the vectors configuration from the collection, if it exists. Return nullopt if the collection does not exist.
std::optional<nlohmann::json> QdrantStore::get_vectors_config() {
    auto res = client_.Get("/collections/" + conf_.collection);

    if (!res) {
        throw std::runtime_error("Qdrant unreachable: " + httplib::to_string(res.error()));
    }
    if (res->status == 404) {
        return std::nullopt;
    }
    if (res->status != 200) {
        throw std::runtime_error("Qdrant HTTP status: " + std::to_string(res->status) + ": " + res->body);
    }

    return nlohmann::json::parse(res->body).at("result").at("config").at("params").at("vectors");
}

/// pvt, create a collection with the specified vectors configuration. Throws if the creation fails.
void QdrantStore::create_collection(const nlohmann::json &vectors) {
    const nlohmann::json body = {{"vectors", vectors}};
    auto r = client_.Put("/collections/" + conf_.collection, body.dump(), "application/json");

    if (!r || r->status != 200) {
        throw std::runtime_error("Cannot create collection: " + (r ? r->body : httplib::to_string(r.error())));
    }
}

/// pvt, check that the specified vectors configuration matches the expected dimension and distance type. Throws if they do not match.
void QdrantStore::check_vector(const nlohmann::json &params, size_t dim) {
    const auto existing = params.at("size").get<size_t>();
    if (existing != dim) {
        throw std::runtime_error("Collection has dim " + std::to_string(existing) +
                                 " but embedder produces " + std::to_string(dim));
    }

    const auto distance = params.at("distance").get<std::string>();
    if (distance != "Cosine") {
        throw std::runtime_error("Collection uses distance " + distance + ", expected Cosine");
    }
}

/// pvt, make a point JSON object from a Chunk and its vector. The vector can be either a single vector or a named vector object.
nlohmann::json QdrantStore::make_point(const Chunk &c, nlohmann::json vector) {
    return {
        {"id", c.id},
        {"vector", std::move(vector)},
        {"payload", {
            {"file_path", c.file_path.generic_string()},
            {"kind", std::string(to_string(c.kind))},
            {"name", c.name},
            {"qualified_name", c.qualified_name},
            {"start_byte", c.start_byte},
            {"end_byte", c.end_byte},
            {"start_line", c.start_line},
            {"end_line", c.end_line},
            {"text", c.text}
        }}
    };
}

/// pvt, put points into the collection. Throws if the operation fails.
void QdrantStore::put_points(const nlohmann::json &body) {
    const std::string payload = body.dump();
    const std::string path = "/collections/" + conf_.collection + "/points?wait=true";
    auto delay = delay_ms;   // copia locale

    for (int i = 1; i <= max_retry; ++i) {
        auto res = client_.Put(path, payload, "application/json");

        if (res && res->status == 200) {
            return;
        }
        if (res && res->status >= 400 && res->status < 500 && res->status != 429) {
            throw std::runtime_error("Qdrant client error (" + std::to_string(res->status) + "): " + res->body);
        }
        if (i == max_retry) {
            if (!res) {
                throw std::runtime_error("Qdrant unreachable after max retries: " + httplib::to_string(res.error()));
            }
            throw std::runtime_error("Qdrant server error (" + std::to_string(res->status) + "): " + res->body);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(delay));
        delay *= 2;
    }
}

// pvt, execute a request function with retries on network errors, 429 and 5xx. 
// Request is passed as a lambda that returns an httplib::Response. If allow_404 is true, a 404 response is returned as-is, otherwise it throws.
template <typename RequestFn>
httplib::Response QdrantStore::execute_with_retry(RequestFn&& request_fn, bool allow_404) {
    auto res = request_fn();

    for (int i = 1; i < max_retry && (!res || res->status == 429 || res->status >= 500); ++i) {
        res = request_fn();
    }

    if (!res) {
        throw std::runtime_error("Qdrant unreachable after max retries: " + httplib::to_string(res.error()));
    }

    if (allow_404 && res->status == 404) {
        return std::move(*res);
    }

    if (res->status != 200) {
        throw std::runtime_error(
            "Qdrant error (" + std::to_string(res->status) + "): " + res->body
        );
    }

    return std::move(*res);
}


/**
 * @brief Ensure that the collection specified in the object configuration exists and has the expected vector dimension.
 * @param dim expected dimension of the vector
 */
void QdrantStore::ensure_collection(size_t dim) {
    const auto vectors = get_vectors_config();

    if (!vectors) {
        create_collection({{"size", dim}, {"distance", "Cosine"}});
        return;
    }
    if (!vectors->contains("size")) {
        throw std::runtime_error("Collection uses named vectors, expected a single vector");
    }
    check_vector(*vectors, dim);
}

/**
 * @brief Ensure that the multivector collection specified in the object configuration exists and has the expected vector dimension.
 * @param v1_name first vector name
 * @param v2_name second vector name
 * @param dim expected dimension of each vector
 */
void QdrantStore::ensure_collection_multivector(const std::string &v1_name,
                                                const std::string &v2_name, size_t dim) {
    if (v1_name == v2_name) {
        throw std::invalid_argument("Vector names must be distinct");
    }
    const auto vectors = get_vectors_config();

    if (!vectors) {
        const nlohmann::json params = {{"size", dim}, {"distance", "Cosine"}};
        create_collection({{v1_name, params}, {v2_name, params}});
        return;
    }
    for (const auto &name : {v1_name, v2_name}) {
        if (!vectors->contains(name)) {
            throw std::runtime_error("Collection is missing the named vector: " + name);
        }
        check_vector(vectors->at(name), dim);
    }
}

void QdrantStore::clear_collection(){
    const nlohmann::json body{{"filter", nlohmann::json::object()}};

    auto res = client_.Post(
        "/collections/" + conf_.collection + "/points/delete?wait=true",
        body.dump(), "application/json");

    if (!res) {
        throw std::runtime_error("Qdrant unreachable: " + httplib::to_string(res.error()));
    }
    if (res->status != 200) {
        throw std::runtime_error("Clear failed: " + res->body);
    }
}

// Only check if a collection exists, do not create it or check its configuration
bool QdrantStore::collection_exists(const std::string &coll_name) {
    if (coll_name.empty()) {
        throw std::invalid_argument("Collection name cannot be empty.");
    }

    const std::string path = "/collections/" + coll_name;
    const auto res = execute_with_retry([&]() { return client_.Get(path); }, /*allow_404=*/true);

    return res.status != 404;
}

// Scroll through all points in the collection and return their IDs (no payload and no vectors).
std::vector<uint64_t> QdrantStore::get_chunk_ids() {
    std::vector<uint64_t> ids;

    nlohmann::json body{
        {"limit", 1000},
        {"with_payload", false},
        {"with_vector", false}
    };

    const std::string path = "/collections/" + conf_.collection + "/points/scroll";

    while (true) {
        const std::string payload = body.dump();
        const auto res = execute_with_retry([&]() {
            return client_.Post(path, payload, "application/json");
        });

        try {
            const auto response_body = nlohmann::json::parse(res.body);
            const auto &result = response_body.at("result");

            for (const auto &point : result.at("points")) {
                ids.push_back(point.at("id").get<uint64_t>());
            }

            const auto &next = result.at("next_page_offset");
            if (next.is_null()) {
                break;
            }
            body["offset"] = next;

        } catch (const nlohmann::json::exception &e) {
            throw std::runtime_error(std::string("Invalid Qdrant response: ") + e.what());
        }
    }

    return ids;
}

/// Upsert into a single vector collection.
void QdrantStore::upsert(const std::vector<Chunk> &chunks, const std::vector<std::vector<float>> &vectors) {
    if (chunks.size() != vectors.size()) {
        throw std::invalid_argument("Chunks and embedding vectors have different sizes.");
    }
    if (chunks.empty()) {
        throw std::invalid_argument("Chunks vector cannot be empty.");
    }

    nlohmann::json body{{"points", nlohmann::json::array()}};
    for (size_t i = 0; i < chunks.size(); ++i) {
        body["points"].push_back(make_point(chunks[i], vectors[i]));
    }
    put_points(body);
}

/// Upsert into a named vectors collection.
/// Each NamedVectors contains two vectors, nv1 and nv2.
void QdrantStore::upsert_multivector(const std::vector<Chunk> &chunks, const std::vector<NamedVectors> &named_vectors) {
    if (chunks.size() != named_vectors.size()) {
        throw std::invalid_argument("Chunks and named vectors have different sizes.");
    }
    if (chunks.empty()) {
        throw std::invalid_argument("Chunks vector cannot be empty.");
    }

    nlohmann::json body{{"points", nlohmann::json::array()}};
    for (size_t i = 0; i < chunks.size(); ++i) {
        const auto &v = named_vectors[i];
        body["points"].push_back(make_point(chunks[i], {{"nv1", v.nv1}, {"nv2", v.nv2}}));
    }
    put_points(body);
}

/**
 * @brief Retrieve points from the collection specified in the object configuration.
 * Using the similarity distance type specified turing the collection initialization, retrieve n (max)
 * most similar points.
 * The query returns a list of results that contains the score and related-point payload. The payload is
 * used to rebuild a Chunk, the chunk and score are inserted into a SearchResult struct and pushed back in
 * the output vector.
 *
 * @param query_vector pre-calculated query vector, make sure to use the same embedder used to compute
 *                     the vector in the collection.
 * @param limit        max results to retrieve.
 * @return             a vector of results.
 */
std::vector<SearchResult> QdrantStore::search(const std::vector<float> &query_vector, const size_t limit) {
    if (query_vector.empty()) {
        throw std::invalid_argument("Query vector cannot be empty.");
    }

    if (limit == 0) {
        throw std::invalid_argument("Limit must be > 0");
    }

    std::cerr << "Searching in collection: " << conf_.collection << std::endl;

    std::vector<SearchResult> out;
    out.reserve(limit);

    const nlohmann::json body{
        {"vector", query_vector},
        {"limit", limit},
        {"with_payload", true}
    };

    const std::string payload = body.dump();

    const std::string path = "/collections/" + conf_.collection + "/points/search";

    for (int i = 1; i <= max_retry; ++i) {
        std::cerr << "SENT: " << body.dump().substr(0, 80) << "...\n";
        auto res = client_.Post(path, payload, "application/json");

        if (res && res->status >= 400 && res->status < 500 && res->status != 429) {
            throw std::runtime_error(
                "Qdrant client error (" + std::to_string(res->status) + "): " + res->body
            );
        }

        if (res && res->status == 200) {

            std::cout << "RESPONSE OK FROM QDRANT" << std::endl;

            try {
                const auto response_body = nlohmann::json::parse(res->body);

                std::cerr << "QDRANT RETURNED: " << response_body.at("result").size() << "\n";

                std::cout << "RESPONSE PARSED" << std::endl;

                for (const auto &result : response_body.at("result")) {
                    const auto &p = result.at("payload");

                    SearchResult r;
                    r.score = result.at("score").get<float>();
                    r.chunk.kind           = chunk_kind_from_string(p.at("kind").get<std::string>());
                    r.chunk.file_path      = p.at("file_path").get<std::string>();
                    r.chunk.name           = p.at("name").get<std::string>();
                    r.chunk.qualified_name = p.at("qualified_name").get<std::string>();
                    r.chunk.start_line     = p.at("start_line").get<std::uint32_t>();
                    r.chunk.end_line       = p.at("end_line").get<std::uint32_t>();
                    r.chunk.start_byte     = p.at("start_byte").get<std::uint32_t>();
                    r.chunk.end_byte     = p.at("end_byte").get<std::uint32_t>();
                    r.chunk.text           = p.at("text").get<std::string>();
                    out.push_back(std::move(r));
                }

                std::cout << "SEARCHRESULTS CREATED" << std::endl;

            } catch (const nlohmann::json::exception& e) {
                throw std::runtime_error(std::string("Invalid Qdrant response: ") + e.what());
            }

            break;
        }

        if (i == max_retry) {
            if (!res) {
                throw std::runtime_error("Qdrant unreachable after max retries: " + httplib::to_string(res.error()));
            }
            throw std::runtime_error("Qdrant server error (" + std::to_string(res->status) + "): " + res->body);
        }
    }
    return out;
}
