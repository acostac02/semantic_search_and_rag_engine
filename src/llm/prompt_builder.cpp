//
// Created by arisu on 19/12/2026.
//
#include "prompt_builder.h"

/**
 * Build the user prompt with the question and the results from the similarity search.
 * Results are already sorted by score (desc), if the built message is too long, the
 * ones with the lower score are discarded.
 *
 * @param question Question to ask to the LLM
 * @param results Retrieved results
 * @param max_chars Max chars that the built prompt must have, to limit the context window.
 * @return The built prompt
 */
std::string build_user_prompt(const std::string& question,
                              const std::vector<SearchResult>& results,
                              const size_t max_chars) {
    std::string out = "Code snippets:\n\n";
    size_t used = 0;

    for (const auto& r : results) {
        const auto& c = r.chunk;
        std::string block = "// " + c.file_path.generic_string() +
                            " (lines " + std::to_string(c.start_line) + "-" +
                            std::to_string(c.end_line) + ")  " + c.qualified_name + "\n" +
                            c.text + "\n\n";

        if (used + block.size() > max_chars) break;

        used += block.size();
        out += block;
    }

    out += "Question: " + question + "\n";
    return out;
}