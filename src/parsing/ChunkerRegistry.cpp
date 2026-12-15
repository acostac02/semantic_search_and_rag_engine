//
// Created by arisu on 15/12/2026.
//

#include "ChunkerRegistry.h"

#include "../../cmake-build-debug/_deps/tree-sitter-src/lib/src/atomic.h"

/**
 * @brief Insert a list of programming languages in the chunker registry map.
 *
 * @param exts list of extension to add
 * @param factory
 */
void ChunkerRegistry::register_language(const std::vector<std::string> &exts, const Factory& factory) {
    const size_t index = ext_to_entry_.size();

    entries_.push_back({factory, nullptr});
    for (const auto& ext : exts) {
        ext_to_entry_[ext] = index;
    }
}

/**
 * @brief Check if the requested extension is supported by checking the occurrence in the map.
 *
 * @param ext Desired extension to check
 * @return true if it's supported
 */
bool ChunkerRegistry::is_supported(const std::filesystem::path &ext) const {
    return ext_to_entry_.contains(ext.string());
}

/**
 * @brief Get the chunker for the language specified in the extension.
 * First get che position of the chunker using the extension to entry list, then access the chunkers list
 * and get the correct chunker.
 * If the desired chunker isn't already created, perform the lazy creation by calling factory().
 *
 * @param ext extension of the desired programming language.
 * @return a pointer to the chunker.
 * @throw std::invalid_argument if the extension is not found in the list.
 */
IChunker *ChunkerRegistry::get_chunker(const std::filesystem::path &ext) {
    const auto it = ext_to_entry_.find(ext.string());

    if (it == ext_to_entry_.end()) {
        throw std::invalid_argument("Invalid extension");
    }

    auto &entry = entries_[it->second];
    if (!entry.instance) {
        entry.instance = entry.factory(); //lazy creation
    }

    return entry.instance.get();
}
