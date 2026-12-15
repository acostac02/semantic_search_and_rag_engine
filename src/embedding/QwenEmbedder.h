//
// Created by arisu on 15/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_QWENEMBEDDER_H
#define SEMANTIC_CODE_RESEARCH_QWENEMBEDDER_H

#include "IEmbedder.h"

#include <httplib.h>


class QwenEmbedder final : public IEmbedder {
public:
    explicit QwenEmbedder(const EmbedderConfig &conf);
    std::vector<std::vector<float>> embedData(const std::vector<std::string> &texts);

private:
    EmbedderConfig conf_;
    httplib::Client client_;
};


#endif //SEMANTIC_CODE_RESEARCH_QWENEMBEDDER_H