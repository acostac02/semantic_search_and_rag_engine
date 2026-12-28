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

/**
 * @brief Ensure if a collection exists, create if not.
 * Check that the specified collection name, if exists, have the correct embedding dimension
 * and the correct distance type.
 * The existence is verified by checking if the response is 404, the collection is created
 * with the parameters specified in the class configuration.
 * @param dim
 */
void QdrantStore::ensure_collection(size_t dim) {
    const std::string path = "/collections/" + conf_.collection;
    auto res = client_.Get(path);

    if (!res) {
        throw std::runtime_error("Qdrant unreachable: " + httplib::to_string(res.error()));
    }

    if (res->status == 404) {
        //not found, create the collection

        nlohmann::json body = {{"vectors", {{"size", dim}, {"distance", "Cosine"}}}};
        auto r = client_.Put(path, body.dump(), "application/json");

        if (!r || r->status != 200) {
            throw std::runtime_error("Cannot create collection: " + (r ? r->body : httplib::to_string(r.error())));
        }
        return;
    }

    if (res->status != 200) {
        throw std::runtime_error("Qdrant HTTP status: " + std::to_string(res->status) + ": " + res->body);
    }

    const auto j = nlohmann::json::parse(res->body);
    const auto &vectors = j.at("result").at("config").at("params").at("vectors");
    const auto &distance = vectors.at("distance");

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
        auto res = client_.Post(path, payload, "application/json");

        // retry on network errors, 429 and 5xx
        for (int i = 1; i < max_retry && (!res || res->status == 429 || res->status >= 500); ++i) {
            res = client_.Post(path, payload, "application/json");
        }

        if (!res) {
            throw std::runtime_error("Qdrant unreachable after max retries: " + httplib::to_string(res.error()));
        }

        if (res->status != 200) {
            throw std::runtime_error(
                "Qdrant error (" + std::to_string(res->status) + "): " + res->body
            );
        }

        try {
            const auto response_body = nlohmann::json::parse(res->body);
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


void QdrantStore::upsert(const std::vector<Chunk> &chunks, const std::vector<std::vector<float> > &vectors) {
    if (chunks.size() != vectors.size()) {
        throw std::invalid_argument("Chunks vector dimension != embedding vector dimension.");
    }
    if (chunks.empty() || vectors.empty()) {
        throw std::invalid_argument("Chunks vector / embedding vector cannot be empty.");
    }

    std::vector<uint64_t> chunk_ids = get_chunk_ids();

    nlohmann::json body;
    body["points"] = nlohmann::json::array();

    for (size_t i = 0; i < chunks.size(); ++i) {
        const auto &c = chunks.at(i);

        body["points"].push_back({
            {"id", c.id},
            {"vector", vectors[i]},
            {
                "payload", {
                    {"file_path", c.file_path.generic_string()},
                    {"kind", std::string(to_string(c.kind))},
                    {"name", c.name},
                    {"qualified_name", c.qualified_name},
                    {"start_byte", c.start_byte},
                    {"end_byte", c.end_byte},
                    {"start_line", c.start_line},
                    {"end_line", c.end_line},
                    {"text", c.text}
                }
            }
        });
    }

    const std::string json_payload = body.dump();

    const std::string path = "/collections/" + conf_.collection + "/points?wait=true";

    for (int i = 1; i <= max_retry; ++i) {
        auto res = client_.Put(path, json_payload, "application/json");

        if (res && res->status == 200) {
            return;
        }

        //client error
        if (res && res->status >= 400 && res->status < 500 && res->status != 429) {
            throw std::runtime_error(
                "Qdrant client error (" + std::to_string(res->status) + "): " + res->body
            );
        }

        if (i == max_retry) {
            if (!res) {
                throw std::runtime_error("Qdrant unreachable after max retries: " + httplib::to_string(res.error()));
            }
            throw std::runtime_error("Qdrant server error (" + std::to_string(res->status) + "): " + res->body);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
        delay_ms *= 2;
    }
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
