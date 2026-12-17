#include <iostream>

#include "infrastructure/ServiceManager.h"
#include "files/file_methods.h"
#include "indexing/Indexer.h"
#include "parsing/lang_chunkers/cpp/CppChunker.h"

#include <tree_sitter/api.h>

#include "embedding/QwenEmbedder.h"
#include "vectordb/QdrantStore.h"

#include "parsing/chunk.h"

extern "C" const TSLanguage *tree_sitter_cpp();

int main(int argc, char* argv[]) {

    try {
        auto env = load_env("C:/Users/arisu/CLionProjects/semantic_code_research/.env");

        std::filesystem::path target_path;

        if (argc > 1) {
            target_path = std::filesystem::path(argv[1]);
        } else {
            if (std::string fallback = get_required_env_str("APP_ROOT", env); !fallback.empty()) {
                target_path = fallback;
            } else {
                throw std::invalid_argument("Project root not found in arguments nor in .env file");
            }
        }

        std::filesystem::path services_path = get_required_env_str("SERVICES_PATH", env);
        std::string qdrant_container = get_required_env_str("QDRANT_CONTAINER", env);
        std::string embedder_container = get_required_env_str("EMBEDDER_CONTAINER", env);
        std::string llm_container = get_required_env_str("LLM_CONTAINER", env);

        std::string qdrant_host = get_required_env_str("QDRANT_HOST", env);
        std::string embedder_host = get_required_env_str("EMBEDDER_HOST", env);
        std::string llm_host = get_required_env_str("LLM_HOST", env);

        std::string embedder_model = get_required_env_str("EMBEDDER_MODEL", env);

        int qdrant_port = get_required_env_int("QDRANT_PORT", env);
        int embedder_port = get_required_env_int("EMBEDDER_PORT", env);
        int llm_port = get_required_env_int("LLM_PORT", env);

        int embedder_dimensions = get_required_env_int("EMBEDDER_DIMENSIONS", env);

        std::cout << embedder_container << std::endl;

        ServiceManager manager(services_path);

        ServiceSpecs qdrant_service{
            qdrant_container,
            qdrant_host,
            qdrant_port,
            "/healthz"
        };

        ServiceSpecs embedder_service{
            embedder_container,
            embedder_host,
            embedder_port,
            "/"
        };

        ServiceSpecs llm_service{
            llm_container,
            llm_host,
            llm_port,
            "/"
        };

        EmbedderConfig embedder_conf{
            embedder_host,
            embedder_port,
            embedder_model,
        };

        Qdrant_config qdrant_conf{
            qdrant_host,
            qdrant_port,
            "code_vectors"
        };

        manager.ensure_running(qdrant_service);
        //manager.ensure_running(embedding_service);
        //manager.ensure_running(llm_service);

        std::vector<std::string> supported_extensions = {".c", ".cpp", ".h", ".hpp"};

        ChunkerRegistry registry{};
        registry.register_language(supported_extensions,
            [] { return std::make_unique<CppChunker>(tree_sitter_cpp()); });

        QwenEmbedder embedder(embedder_conf);
        QdrantStore qdrant_store(qdrant_conf);

        qdrant_store.ensure_collection(embedder_dimensions); //here

        Indexer indexer(embedder, registry, qdrant_store, manager, embedder_service);

        indexer.index_project(target_path);

    } catch (const std::exception &e) {
        std::cerr << "An error occurred in main function: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
