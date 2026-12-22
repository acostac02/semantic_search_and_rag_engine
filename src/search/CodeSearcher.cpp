//
// Created by arisu on 19/12/2026.
//

#include "CodeSearcher.h"

CodeSearcher::CodeSearcher(
    IEmbedder &embedder,
    IVectorStore &vector_store
    ) :
embedder_(embedder),
vector_store_(vector_store){}

std::vector<SearchResult> CodeSearcher::search(const std::string &query, const int limit) const {

    if (query.empty()) {
        throw std::invalid_argument("query cannot be empty");
    }

    const auto vect = embedder_.embed_query(query);

    auto r = vector_store_.search(vect, limit);
    std::cerr << "SEARCHER OUT: " << r.size() << " (limit=" << limit << ")\n";
    return r;

}
