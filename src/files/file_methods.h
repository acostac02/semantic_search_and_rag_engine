//
// Created by arisu on 14/12/2026.
//
#ifndef SEMANTIC_CODE_RESEARCH_FILE_ITERATOR_H
#define SEMANTIC_CODE_RESEARCH_FILE_ITERATOR_H

#include <filesystem>
#include <functional>
#include <vector>

void root_exists(const std::filesystem::path &node);

void discover_source_files(
    const std::filesystem::path& node,
    std::vector<std::filesystem::path>& path_vector,
    const std::function<bool(const std::filesystem::path& ext)>& is_supported
    );

std::string read_file(const std::filesystem::path& p);

#endif //SEMANTIC_CODE_RESEARCH_FILE_ITERATOR_H
