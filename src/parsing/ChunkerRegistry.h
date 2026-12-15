//
// Created by arisu on 15/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_CHUNKERREGISTRY_H
#define SEMANTIC_CODE_RESEARCH_CHUNKERREGISTRY_H

#include <functional>

#include "IChunker.h"

class ChunkerRegistry {
public:

    using Factory = std::function<std::unique_ptr<IChunker>()>;

    void register_language(const std::vector<std::string> &exts, const Factory& factory);

    bool is_supported(const std::filesystem::path &ext) const;

    IChunker* get_chunker(const std::filesystem::path &ext);

private:

    struct Entry {
        Factory factory;
        std::unique_ptr<IChunker> instance; //real chunker
    };

    std::vector<Entry> entries_; //One element per-language
    std::unordered_map<std::string, size_t> ext_to_entry_;
};


#endif //SEMANTIC_CODE_RESEARCH_CHUNKERREGISTRY_H