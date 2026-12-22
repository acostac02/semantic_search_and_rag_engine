//
// Created by arisu on 19/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_ERRORS_H
#define SEMANTIC_CODE_RESEARCH_ERRORS_H
#include <httplib.h>
#include <string>

// Returns the described response error
inline std::string describe_error(const httplib::Result& res) {
    if (!res) {
        return "Embedder request failed: " + httplib::to_string(res.error());
    }
    return "Embedder returned HTTP " + std::to_string(res->status) + ": " + res->body;
}

#endif //SEMANTIC_CODE_RESEARCH_ERRORS_H