//
// Created by arisu on 15/12/2026.
//

#include "Indexer.h"

#include "embedding/IEmbedder.h"
#include "parsing/ChunkerRegistry.h"
#include "parsing/chunk.h"
#include "vectordb/IVectorStore.h"
#include "files/file_methods.h"

#include <filesystem>
#include <iostream>
#include <unordered_set>

namespace {
    constexpr uint32_t kMaxBatchItems = 2;

     /**
     * Implementation of Fowler–Noll–Vo hash function to build the chunk id (for the qdrant point)
     * with the three chunk filed:
     * - file path;
     * - qualified name;
     * - content (text).
     *
     * For each field to be hashed (file_path, qualified_name, text):
     * 1. For each byte of data in the field:
     *    hash = (hash XOR byte) * prime
     * 2. At the end of the field, process the 0xFF delimiter:
     *    hash = (hash XOR 0xFF) * prime
     *
     * @param c chunk to generate the id.
     * @return a deterministic uint64_t id.
     */
     uint64_t generate_chunk_id(const Chunk &c) {
        constexpr uint64_t prime = 1099511628211ULL;
        uint64_t hash = 14695981039346656037ULL;

        auto hash_bytes = [&](const std::string_view sv) {
            for (const unsigned char ch: sv) {
                hash ^= ch;
                hash *= prime;
            }

            hash ^= 0xFF;
            hash *= prime;
        };

        hash_bytes(c.file_path.generic_string());
        hash_bytes(c.qualified_name);
        hash_bytes(c.text);

        return hash;
    }

    std::string to_utf8(const std::filesystem::path &p) {
    const std::u8string u8 = p.generic_u8string();   
    return {u8.begin(), u8.end()};
}
}

Indexer::Indexer(
    IEmbedder &embedder,
    ChunkerRegistry &registry,
    IVectorStore &vector_store,
    IndexMode &index_mode
) : embedder_(embedder),
    registry_(registry),
    vector_store_(vector_store),
    index_mode_(index_mode)
    {}

/**
 * @brief Flushes the pending chunk by calling the embedder model and the storage.
 * Build for each chunk the text to send to the embedder by concatenating the path,
 * qualified name and chunk text, separated by newlines.
 * After the response, check the output vector length correctness. After the call
 * to the storage, clear the pending list.
 */
void Indexer::flush() {

    std::cout << "Pending size: " << pending_.size() << "\n" << std::endl;

    if (pending_.empty()) return;

        if (index_mode_ == IndexMode::SingleVector) {
            flush_single();   
        } else if (index_mode_ == IndexMode::NamedVectors) {
            flush_named();   
        }
        pending_.clear();
}

/// pvt, flushes the pending chunk into a single vector collection. 
void Indexer::flush_single(){
    std::vector<std::string> texts;
    texts.reserve(pending_.size());

    for (auto &c: pending_) {
        texts.push_back(c.text); //
    }

    const auto vectors = embedder_.embed_documents(texts);
    std::cout << "Returned vectors: " << vectors.size() << std::endl;

    if (vectors.size() != pending_.size()) {
        throw std::runtime_error("Embedder returned a wrong number of vectors.");
    }

    vector_store_.upsert(pending_, vectors);
    pending_.clear();
}

/// pvt, flushes the pending chunk into a named vectors collection. 
void Indexer::flush_named() {
    std::vector<std::string> nv1_texts;
    nv1_texts.reserve(pending_.size());

    std::vector<std::string> nv2_texts;
    nv2_texts.reserve(pending_.size());

    // qname_text_collection_mv: nv1 = qualified_name, nv2 = text
    for (const auto &c : pending_) { //
        nv1_texts.push_back(c.qualified_name);
        nv2_texts.push_back(c.text);
    }

    auto nv1_vectors = embedder_.embed_documents(nv1_texts);
    auto nv2_vectors = embedder_.embed_documents(nv2_texts);

    if (nv1_vectors.size() != pending_.size() || nv2_vectors.size() != pending_.size()) {
        throw std::runtime_error("Embedder returned a wrong number of vectors.");
    }

    std::vector<NamedVectors> named_vectors;
    named_vectors.reserve(pending_.size());

    for (size_t i = 0; i < pending_.size(); ++i) {
        named_vectors.push_back({std::move(nv1_vectors[i]), std::move(nv2_vectors[i])});
    }

    vector_store_.upsert_multivector(pending_, named_vectors);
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
void Indexer::index_project(const std::filesystem::path &root, bool clear_collection) {
    if(clear_collection){
       vector_store_.clear_collection(); 
    }

    root_exists(root);

    std::vector<std::filesystem::path> files;

    discover_source_files(
        root, files, [&](const std::filesystem::path &ext) {
            return registry_.is_supported(ext);
        });


    const auto existing = vector_store_.get_chunk_ids();
    std::unordered_set<std::uint64_t> known(existing.begin(), existing.end());

    int total_skipped = 0;

    int iteration = 0;
    int numfiles = files.size();

    for (const auto &file: files) {
        std::cerr << "FILE ITERATION: "<< ++iteration <<"/"<<numfiles<<std::endl;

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

            const auto rel = std::filesystem::relative(file, root);
            chunks = c->getChunks(rel, content);

        } catch (const std::exception &e) {
            std::cerr << "Skipping " << file << ": " << e.what() << "\n";
        }

        int chunknum = chunks.size();
        int chunkcnt = 0;

        for (auto &ch : chunks) {

            std::cerr << "CHUNK ITERATION: " << ++chunkcnt << "/" << chunknum << std::endl;

            if (ch.kind == ChunkKind::Declaration) {
                continue;
            }

            ch.id = generate_chunk_id(ch);
            if (!known.insert(ch.id).second) { //skip already inserted chunks by checking the unique id
                std::cout << "Skipping an already inserted chunk, total skipped: " << ++total_skipped << "\n" << std::endl;
                continue;   
            }
            pending_.push_back(std::move(ch));
        
            if (pending_.size() == kMaxBatchItems) {
                flush();
            }
        }

        std::cout << "\n" << std::endl;
    }
    flush();
}
