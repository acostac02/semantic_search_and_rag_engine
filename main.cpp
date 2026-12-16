#include <iostream>

#include "infrastructure/ServiceManager.h"
#include "files/file_methods.h"

int main() {
    try {
        auto env = load_env("C:/Users/arisu/CLionProjects/semantic_code_research/.env");

        std::filesystem::path services_path = get_required_env_str("SERVICES_PATH", env);
        std::string qdrant_container        = get_required_env_str("QDRANT_CONTAINER", env);
        std::string embedder_container      = get_required_env_str("EMBEDDER_CONTAINER", env);
        std::string llm_container           = get_required_env_str("LLM_CONTAINER", env);

        std::string qdrant_host   = get_required_env_str("QDRANT_HOST", env);
        std::string embedder_host = get_required_env_str("EMBEDDER_HOST", env);
        std::string llm_host      = get_required_env_str("LLM_HOST", env);

        int qdrant_port = get_required_env_int( "EMBEDDER_PORT", env);
        int embedder_port = get_required_env_int( "EMBEDDER_PORT", env);
        int llm_port = get_required_env_int( "LLM_PORT", env);

        std::cout << embedder_container << std::endl;

        ServiceManager manager(services_path);

        ServiceSpecs qdrant_service{
            qdrant_container,
            qdrant_host,
            qdrant_port,
            "/healthz"
        };

        ServiceSpecs embedding_service{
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

        manager.ensure_running(qdrant_service);
        //manager.ensure_running(embedding_service);
        //manager.ensure_running(llm_service);

    } catch (const std::exception &e) {
        std::cerr << "An error occurred in main function: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
