//
// Created by arisu on 19/12/2026.
//

#ifndef SEMANTIC_CODE_RESEARCH_PROMPT_H
#define SEMANTIC_CODE_RESEARCH_PROMPT_H

#include <string>
#include <string_view>
#include <vector>
#include "vectordb/IVectorStore.h"

inline constexpr std::string_view kSystemPrompt =
    "You are a code assistant. Answer using ONLY the provided code snippets. "
    "If the answer is not in them, say you cannot find it. "
    "Cite the file path and line range of every snippet you rely on. "
    "Be concise.";

std::string build_user_prompt(const std::string& question,
                              const std::vector<SearchResult>& results,
                              size_t max_chars = 12000);


#endif //SEMANTIC_CODE_RESEARCH_PROMPT_H
