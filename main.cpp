#include <iostream>
#include <tree_sitter/api.h>

#ifdef WIN_32
#include <windows.h>
#endif

#include "infrastructure/ServiceManager.h"
#include "files/file_methods.h"
#include "indexing/Indexer.h"
#include "parsing/lang-chunkers/cpp/CppChunker.h"
#include "embedding/QwenEmbedder.h"
#include "infrastructure/ScopedService.h"
#include "llm/ILlm.h"
#include "llm/OllamaLlm.h"
#include "llm/prompt_builder.h"
#include "vectordb/QdrantStore.h"
#include "search/CodeSearcher.h"

#include "testing/retrieval-metrics.h"


#include <stdexcept>
#include <nlohmann/json.hpp>

extern "C" const TSLanguage *tree_sitter_cpp();

namespace {
    void evaluate(std::filesystem::path gold_path,
             ServiceManager &manager,
             ServiceSpecs &embedder_specs,

             IEmbedder &embedder,

             const std::string &qdrant_host,
             int qdrant_port,

             const std::vector<std::string> &collection_names
            ){

        for(const auto &c : collection_names){

            Qdrant_config qdrant_conf{
            qdrant_host,
            qdrant_port,
            c,
            };

            QdrantStore qdrant_store(qdrant_conf);
            CodeSearcher code_searcher(embedder, qdrant_store); //

            std::cout << "EVAULATION FOR COLLECTION: " << c << std::endl;
            run_evaluation(gold_path, manager, embedder_specs, code_searcher);
            std::cout <<"\n"<<std::endl;
        }
    }
}

int main(int argc, char* argv[]) {

    try {

        //due to console output glitch
#ifdef WIN_32
        SetConsoleOutputCP(CP_UTF8)
#endif
        const auto env_path = std::filesystem::path("../.env");
        auto env = load_env(env_path);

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
        std::string llm_model = get_required_env_str("LLM_MODEL", env);

        std::string gold_path = get_required_env_str("GOLD_PATH", env);

        int qdrant_port = get_required_env_int("QDRANT_PORT", env);
        int embedder_port = get_required_env_int("EMBEDDER_PORT", env);
        int llm_port = get_required_env_int("LLM_PORT", env);

        int embedder_dimensions = get_required_env_int("EMBEDDER_DIMENSIONS", env);

        ServiceManager manager(services_path);

        ServiceSpecs qdrant_service{
            qdrant_container,
            qdrant_host,
            qdrant_port,
            "/healthz",
            true
        };

        ServiceSpecs embedder_service{
            embedder_container,
            embedder_host,
            embedder_port,
            "/",
            true
        };

        ServiceSpecs llm_service{
            llm_container,
            llm_host,
            llm_port,
            "/",
            true
        };

        EmbedderConfig embedder_conf{
            .host=embedder_host,
            .port=embedder_port,
            .model=embedder_model,
            .timeout_s=300
        };

        Qdrant_config qdrant_conf{
            qdrant_host,
            qdrant_port,
            "path_qname_text_collection_sv",
        };

        LlmConfig llm_config{
            llm_host,
            llm_port,
            llm_model,
            300
        };

        manager.ensure_running(qdrant_service);

        std::vector<std::string> supported_extensions = {".c", ".cpp", ".h", ".hpp", ".cc"};

        ChunkerRegistry registry{};
        registry.register_language(supported_extensions,
            [] { return std::make_unique<CppChunker>(tree_sitter_cpp()); });

        QwenEmbedder embedder(embedder_conf);
        QdrantStore qdrant_store(qdrant_conf);
        CodeSearcher code_searcher(embedder, qdrant_store);

        qdrant_store.ensure_collection(embedder_dimensions);

        //INDEX THE PROJECT
        //Build indexer, build the scoped service (manages the automatic compose up and stop of the embedder)
        //and index the project
        
        {
            auto index_mode = IndexMode::SingleVector;
            Indexer indexer(embedder, registry, qdrant_store, index_mode);
            ScopedService guard(manager, embedder_service);
            indexer.index_project(target_path, true);
        }
        

        //std::vector<std::string> collection_names = {"path_qname_test_collection_sv","qname_text_collection_sv"};
        //evaluate(gold_path, manager, embedder_service, embedder, qdrant_host, qdrant_port, collection_names);

        //EXAMPLE OF SEARCH
        /*
        const std::string query = "Where user login is managed?";
        std::vector<SearchResult> results;

        {
            ScopedService guard(manager, embedder_service);
            results = code_searcher.search(query, 8);
        }

        if (results.empty()) {
            std::cout << "No result found.\n";
            return 0;
        }

        {
            ScopedService guard(manager, llm_service);
            OllamaLlm llm(llm_config);

            const std::string user = build_user_prompt(query, results);
            const std::string answer = llm.generate(std::string(kSystemPrompt), user);
            std::cout << answer << "\n";
        }
            */

    } catch (const std::exception &e) {
        std::cerr << "An error occurred in main function: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
