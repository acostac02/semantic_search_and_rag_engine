//
// Created by arisu on 19/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_OLLAMALLM_H
#define SEMANTIC_CODE_RESEARCH_OLLAMALLM_H
#include <httplib.h>

#include "ILlm.h"

class OllamaLlm final : public ILlm {
public:
    explicit OllamaLlm(const LlmConfig &llm_config);
    std::string generate(const std::string &system, const std::string &user) override;

    private:
    httplib::Client client_;
    LlmConfig llm_config_;
};

#endif //SEMANTIC_CODE_RESEARCH_OLLAMALLM_H