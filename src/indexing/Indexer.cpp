//
// Created by arisu on 15/12/2026.
//

#include "Indexer.h"

#include "embedding/IEmbedder.h"
#include "parsing/ChunkerRegistry.h"
#include "vectordb/IVectorStore.h"
#include "files/file_methods.h"

#include <filesystem>
#include <iostream>

#include "infrastructure/ScopedService.h"

namespace {
    constexpr uint32_t kMaxBatchItems = 5;
}

Indexer::Indexer(
    IEmbedder &embedder,
    ChunkerRegistry &registry,
    IVectorStore &vector_store,
    ServiceManager &service_manager,
    ServiceSpecs &embedder_specs
) : embedder_(embedder),
    registry_(registry),
    vector_store_(vector_store),
    service_manager_(service_manager),
    embedder_specs_(embedder_specs) {
}

/**
 * @brief Flushes the pending chunk by calling the embedder model and the storage.
 * Build for each chunk the text to send to the embedder by concatenating the path,
 * qualified name and chunk text, separated by newlines.
 * After the response, check the output vector length correctness. After the call
 * to the storage, clear the pending list.
 */
void Indexer::flush() {
    if (pending_.empty()) {
        std::cerr << "Found an empty pending vector during flush" << std::endl;
        return;
    }

    std::cout << "Pending size: " << pending_.size() << std::endl;

    std::vector<std::string> texts;
    texts.reserve(pending_.size());

    for (auto &c: pending_) {
        texts.push_back(c.file_path.generic_string() + "\n" + c.qualified_name + "\n" + c.text);
    }

    const auto vectors = embedder_.embed(texts);
    std::cout << "Returned vectors: " << vectors.size() << std::endl;

    if (vectors.size() != pending_.size()) {
        throw std::runtime_error("Embedder returned a wrong number of vectors.");
    }

    vector_store_.upsert(pending_, vectors);
    pending_.clear();
}

/**
 * @brief Indexes the project from the specified root.
 * First discover source file with a supported extension, this permits also to
 * skip, for example, all the .git files.
 * For each file, call the correct chunker for the actual file extension, build
 * the chunks and flush to embedder and storage when the pending vector reaches
 * a max size, specified in the field "kMaxBatchItems".
 *
 * Embedder and storage errors are not managed in this function, the inner try
 * catches chunker propagated / generated errors.
 *
 * @param root the project root path
 */
void Indexer::index_project(const std::filesystem::path &root) {
    root_exists(root);

    std::vector<std::filesystem::path> files;

    discover_source_files(
        root, files, [&](const std::filesystem::path &ext) {
            return registry_.is_supported(ext);
        });

    ScopedService embedder_guard(service_manager_, embedder_specs_);

    for (const auto &file: files) {
        std::vector<Chunk> chunks;

        try {
            IChunker *c = registry_.get_chunker(file.extension());
            if (!c) {
                std::cerr << "Registry returned a null chunker pointer for the extension "
                        << file.extension()
                        << "\nin file:"
                        << file.string()
                        << std::endl;
                continue;
            }

            std::string content = read_file(file);
            if (content.empty()) {
                std::cerr << "Empty file found during indexing, skipping: " << file << std::endl;
                continue;
            }

            chunks = c->getChunks(file, content);
        } catch (const std::exception &e) {
            std::cerr << "Skipping " << file << ": " << e.what() << "\n";
        }

        for (auto &ch: chunks) {
            pending_.push_back(ch);

            if (pending_.size() == kMaxBatchItems) {
                flush();
            }
        }
    }
    flush();
}
