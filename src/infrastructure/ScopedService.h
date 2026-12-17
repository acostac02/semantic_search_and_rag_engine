//
// Created by arisu on 17/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_SCOPEDSERVICE_H
#define SEMANTIC_CODE_RESEARCH_SCOPEDSERVICE_H
#include <iostream>

#include "ServiceManager.h"

class ScopedService {
public:
    ScopedService(ServiceManager& manager, const ServiceSpecs& spec);

    ~ScopedService();

    ScopedService(const ScopedService&) = delete;
    ScopedService& operator=(const ScopedService&) = delete;

private:
    ServiceManager& manager_;
    ServiceSpecs spec_;
};


#endif //SEMANTIC_CODE_RESEARCH_SCOPEDSERVICE_H