//
// Created by arisu on 17/12/2026.
//

#include "ScopedService.h"

// RAII guard for automatic lifecycle management of a Docker service.
// Ensures the specified service is running upon construction and stops it when the object goes out of scope.

ScopedService::ScopedService(ServiceManager& manager, const ServiceSpecs& spec)
       : manager_(manager), spec_(spec) {
    manager_.ensure_running(spec_);
}

ScopedService::~ScopedService() {
    try {
        manager_.stop_container(spec_);
    } catch (const std::exception& e) {
        std::cerr << "Warning: failed to stop service " << spec_.name
                  << ": " << e.what() << "\n";
    }
}
