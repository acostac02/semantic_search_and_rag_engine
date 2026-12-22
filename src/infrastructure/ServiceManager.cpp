//
// Created by arisu on 16/12/2026.
//

#include "ServiceManager.h"

#include <httplib.h>
#include <stdexcept>

namespace {
    constexpr int kWaitTimeoutS = 3600;   // permits the first download of the model
}

ServiceManager::ServiceManager(std::filesystem::path &service_path) : compose_file_(service_path) {
}

/**
 * @brief Checks if a docker service is up by sending a health request.
 *
 * @param spec the service spec struct
 * @return true if the service is up (response with 200 as status).
 */
bool ServiceManager::is_up(const ServiceSpecs &spec) const {
    httplib::Client client(spec.host, spec.port);
    client.set_connection_timeout(1);
    client.set_read_timeout(2, 0);

    auto res = client.Get(spec.health_path);
    if (!res) std::cerr << "probe error: " << httplib::to_string(res.error()) << "\n";
    else if (res->status != 200) std::cerr << "probe status: " << res->status << "\n";
    return res && res->status == 200;
}

/**
 * @brief check and compose a docker container.
 * The service spec passed as argument contains:
 * - service name
 * - host
 * - port
 * - health path
 * First check if the service is already active by calling the is_up function and then
 * calls the docker compose.
 *
 * @param spec service spec struct.
 * @throw std::runtime_error if the service does not become ready after the last 30 is_up
 * checks.
 *
 */
void ServiceManager::ensure_running(const ServiceSpecs &spec) {
    if (!spec.has_healthcheck && is_up(spec)) {
        return;
    }

    const std::string cmd = "docker compose -f \"" + compose_file_.string() +
                            "\" up -d --wait --wait-timeout " + std::to_string(kWaitTimeoutS) +
                            " " + spec.name;

    if (std::system(cmd.c_str()) != 0) {
        throw std::runtime_error("Cannot start '" + spec.name +
                                 "': Docker unavailable, compose failed, or the service "
                                 "did not become healthy in time (check: docker logs " +
                                 spec.name + ")");
    }

    for (int i = 0; i < 20; ++i) {
        if (is_up(spec)) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    throw std::runtime_error("Service '" + spec.name + "' is healthy but unreachable on " +
                             spec.host + ":" + std::to_string(spec.port));
}

///Stops a docker container
void ServiceManager::stop_container(const ServiceSpecs &spec) {
    const std::string cmd = "docker compose -f \"" + compose_file_.string() +
                            "\" stop " + spec.name;
    if (std::system(cmd.c_str()) != 0) {
        throw std::runtime_error("Cannot stop '" + spec.name + "'");
    }
}

//Execute the simil-compose down to a single container
void ServiceManager::remove_service(const ServiceSpecs &spec) {
    const std::string cmd = "docker compose -f \"" + compose_file_.string() +
                            "\" rm -s -f " + spec.name;
    if (std::system(cmd.c_str()) != 0) {
        throw std::runtime_error("Cannot remove '" + spec.name + "'");
    }
}
