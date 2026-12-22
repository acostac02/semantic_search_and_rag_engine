//
// Created by arisu on 16/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_SERVICEMANAGER_H
#define SEMANTIC_CODE_RESEARCH_SERVICEMANAGER_H
#include <filesystem>
#include <string>

struct ServiceSpecs {
    std::string name;
    std::string host;
    int port;
    std::string health_path;
    bool has_healthcheck = false;
};


class ServiceManager {
public:
    explicit ServiceManager(std::filesystem::path &service_path);
    void ensure_running(const ServiceSpecs &spec);
    void remove_service(const ServiceSpecs &spec);
    void stop_container(const ServiceSpecs &spec);

    bool is_up(const ServiceSpecs &spec) const;

    private:

    std::filesystem::path compose_file_;
};


#endif //SEMANTIC_CODE_RESEARCH_SERVICEMANAGER_H