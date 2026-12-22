//
// Created by arisu on 15/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_IEMBEDDER_H
#define SEMANTIC_CODE_RESEARCH_IEMBEDDER_H
#include <string>
#include <vector>

struct EmbedderConfig {
    std::string host;      //HOST
    int port;              //PORT
    std::string model;     //MODEL
    int timeout_s = 60;
};

class IEmbedder {
public:
    virtual ~IEmbedder() = default;

    virtual std::vector<std::vector<float> > embed_documents(const std::vector<std::string> &texts) = 0;
    virtual std::vector<float> embed_query(const std::string &query) = 0;
};

#endif //SEMANTIC_CODE_RESEARCH_IEMBEDDER_H
