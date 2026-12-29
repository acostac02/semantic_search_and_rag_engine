//
// Created by arisu on 22/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_TESTING_H
#define SEMANTIC_CODE_RESEARCH_TESTING_H

#include <cmath>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <algorithm>
#include <iostream>

#include "infrastructure/ScopedService.h"
#include "infrastructure/ServiceManager.h"
#include "search/CodeSearcher.h"
#include "vectordb/IVectorStore.h"

/**
 * @brief A single expected result for a gold query.
 *
 * The match is exact on both fields: the chunk's qualified name (namespace included, e.g. "fr::URL::parse")
 * and its kind (function, declaration...).
 */
struct Expected {
    std::string name;
    ChunkKind kind = ChunkKind::Function;
};

/**
 * @brief One entry of the gold set: a natural-language query and the chunks that a correct retrieval should return.
 */
struct GoldItem {
    std::string q;
    std::vector<Expected> expected;
};

/**
 * @brief Retrieval metrics of a single query at a given k.
 */
struct Metrics {
    double recall = 0.0;       ///< Found expected chunks / total expected chunks.
    double hit = 0.0;          ///< 1 if at least one expected chunk was found, else 0.
    double mrr = 0.0;          ///< 1 / rank of the best-ranked expected chunk, 0 if none.
    double ndcg = 0.0;         ///< Normalized Discounted Cumulative Gain 
    std::vector<size_t> ranks; ///< 1-based rank of each expected chunk (same order as
                               ///< GoldItem::expected), 0 if not found in the top k.
};

/**
 * @brief Loads the gold set from a JSON file.
 *
 * Expected format: an array of objects with a "q" string and an "expected" array.
 * Each expected element is either a plain string (qualified name, kind defaults to "function")
 * or an object {"name": ..., "kind": ...}.
 *
 * @param path Path of the JSON file.
 * @return The parsed gold items.
 * @throws std::runtime_error If the file cannot be opened or the JSON is
 *         malformed or does not match the expected format.
 */
inline std::vector<GoldItem> load_gold(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open gold file: " + path.string());

    std::vector<GoldItem> gold;
    try {
        const auto j = nlohmann::json::parse(in);
        for (const auto& item : j) {
            GoldItem g;
            g.q = item.at("q").get<std::string>();
            for (const auto& e : item.at("expected")) {
                Expected ex;
                if (e.is_string()) {
                    ex.name = e.get<std::string>();
                } else {
                    ex.name = e.at("name").get<std::string>();
                    ex.kind = chunk_kind_from_string(e.value("kind", "function"));
                }
                g.expected.push_back(std::move(ex));
            }
            gold.push_back(std::move(g));
        }
    } catch (const nlohmann::json::exception& e) {
        throw std::runtime_error(std::string("Invalid gold file: ") + e.what());
    }
    return gold;
}

inline bool matches(const std::string &qualified, const std::string &expected) {
    return qualified == expected;
}

/**
 * @brief Computes the retrieval metrics of one query over its top-k results.
 *
 * An expected chunk is counted as found if one of the first k hits has the same qualified name
 * and the same kind. Each expected chunk counts at most once, even if duplicated in the results.
 *
 * @param g Gold item (query and expected chunks).
 * @param hits Search results, already sorted by decreasing score.
 * @param k Number of results to consider (clamped to hits.size()).
 * @return Recall, hit, MRR and the per-expected rank (0 = not found).
 */
inline Metrics evaluate_one(const GoldItem& g,
                     const std::vector<SearchResult>& hits,
                     const size_t k) {
    Metrics m;
    m.ranks.assign(g.expected.size(), 0);

    const size_t n = std::min(k, hits.size());
    size_t found = 0;
    size_t best_rank = 0;

    for (size_t j = 0; j < g.expected.size(); ++j) {
        const auto& e = g.expected[j];

        for (size_t i = 0; i < n; ++i) {
            const auto& c = hits[i].chunk;
            if (c.kind == e.kind && c.qualified_name == e.name) {
                m.ranks[j] = i + 1;
                ++found;
                if (best_rank == 0 || i + 1 < best_rank) best_rank = i + 1;
                break;
            }
        }
    }

    m.recall = g.expected.empty() ? 0.0 : static_cast<double>(found) / g.expected.size();
    m.hit    = found > 0 ? 1.0 : 0.0;
    m.mrr    = best_rank > 0 ? 1.0 / static_cast<double>(best_rank) : 0.0;

    double dcg = 0.0;
    for (const size_t rank : m.ranks) {
        if (rank > 0) {
            dcg += 1.0 / std::log2(static_cast<double>(rank) + 1.0);
        }
    }

    double idcg = 0.0;
    const size_t ideal = std::min(k, g.expected.size());
    for (size_t r = 1; r <= ideal; ++r) {
        idcg += 1.0 / std::log2(static_cast<double>(r) + 1.0);
    }

    m.ndcg = idcg > 0.0 ? dcg / idcg : 0.0;
    return m;
}

/**
 * @brief Runs the retrieval evaluation over a gold set and prints the results.
 *
 * Each query is searched once with the largest k; the smaller k values reuse
 * the top of the same ranking. The embedder container is started only for the
 * search phase and stopped before the metrics are computed.
 * For every query it prints expected and retrieved chunks, and the missing
 * ones for queries with no hit in the top 5. At the end it prints the mean
 * recall, hit rate and MRR for each k.
 *
 * @param gold_path Path of the gold JSON file (use an absolute path).
 * @param manager Manager used to start and stop the embedder container.
 * @param embedder_service Spec of the embedder service.
 * @param code_searcher Searcher used to retrieve chunks for each query.
 * @throws std::runtime_error If the gold file is invalid, or the embedder or
 *         the vector store fail.
 */
inline void run_evaluation(const std::filesystem::path& gold_path,
                    ServiceManager& manager,
                    const ServiceSpecs& embedder_service,
                    const CodeSearcher& code_searcher) {

    const std::vector<GoldItem> gold = load_gold(gold_path);
    if (gold.empty()) {
        std::cout << "Gold set is empty.\n";
        return;
    }

    const std::vector<size_t> ks = {1, 3, 5, 10};
    const size_t k_max = ks.back();

    std::vector<std::vector<SearchResult>> all_hits;
    all_hits.reserve(gold.size());

    //start embedder container
    {
        ScopedService guard(manager, embedder_service);
        for (const auto& g : gold) {
            all_hits.push_back(code_searcher.search(g.q, k_max));
        }
    }  //stop embedder container

    std::map<size_t, Metrics> sum;

    for (size_t i = 0; i < gold.size(); ++i) {
        const auto& g = gold[i];
        const auto& hits = all_hits[i];

        std::cout << "results for query: " << g.q << "\n\n";
        std::cout << "ground truths: " << "\n";

        for (auto &truth = g.expected; auto &eg : truth) {
            std::cout << eg.name << std::endl;
        }
        std::cout << "\n\n";

        if (hits.empty()) {
            std::cout << "[WARN] no results for: " << g.q << "\n";
        }

        std::cout << "retrieved: " << std::endl;

        auto &sr = all_hits[i];
        std::cout << sr.size() << std::endl;

        for (auto &j : sr) {
            std::cout << j.chunk.qualified_name << std::endl;
        }

        for (const size_t k : ks) {
            const Metrics m = evaluate_one(g, hits, k);
            sum[k].recall += m.recall;
            sum[k].hit    += m.hit;
            sum[k].mrr    += m.mrr;
            sum[k].ndcg   += m.ndcg;

            if (k == 5 && m.hit == 0.0) {                  // fail diagnostic
                std::cout << "\nFAIL@5: " << g.q << "\n";
                for (const auto& e : g.expected) {
                    std::cout << "  expected: " << e.name
                              << " (" << to_string(e.kind) << ")\n";
                }
                std::cout << "  got:\n";
                for (size_t r = 0; r < std::min<size_t>(5, hits.size()); ++r) {
                    std::cout << "    " << r + 1 << ". "
                              << hits[r].chunk.qualified_name
                              << " (" << to_string(hits[r].chunk.kind) << ")  score="
                              << std::fixed << std::setprecision(3) << hits[r].score << "\n";
                }
            }
        }
    }

    const double n = static_cast<double>(gold.size());
    std::cout << "\n=== " << gold.size() << " queries ===\n";
    for (const size_t k : ks) {
        std::cout << "k=" << std::setw(2) << k
                  << "  recall=" << std::fixed << std::setprecision(3) << sum[k].recall / n
                  << "  hit="    << sum[k].hit / n
                  << "  mrr="    << sum[k].mrr / n
                  << "  ndcg="   << sum[k].ndcg / n << "\n";
    }
}

#endif //SEMANTIC_CODE_RESEARCH_TESTING_H