//
// Created by arisu on 19/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_ILLM_H
#define SEMANTIC_CODE_RESEARCH_ILLM_H
#include <string>

struct LlmConfig {
        std::string host;
        int port;
        std::string model;
        int timeout_s = 60;
};

class ILlm {
    public:
    virtual ~ILlm() = default;
    virtual std::string generate(const std::string &system, const std::string &user) = 0;
};

#endif //SEMANTIC_CODE_RESEARCH_ILLM_H