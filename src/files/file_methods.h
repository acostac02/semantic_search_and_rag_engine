//
// Created by arisu on 14/12/2026.
//
#ifndef SEMANTIC_CODE_RESEARCH_FILE_ITERATOR_H
#define SEMANTIC_CODE_RESEARCH_FILE_ITERATOR_H

#include <filesystem>
#include <vector>

std::vector<std::filesystem::path> discover_source_files(const std::filesystem::path& root_path);

std::string read_file(const std::filesystem::path& p);

#endif //SEMANTIC_CODE_RESEARCH_FILE_ITERATOR_H
