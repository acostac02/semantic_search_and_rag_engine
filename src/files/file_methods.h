//
// Created by arisu on 14/12/2026.
//
#ifndef SEMANTIC_CODE_RESEARCH_FILE_ITERATOR_H
#define SEMANTIC_CODE_RESEARCH_FILE_ITERATOR_H

#include <filesystem>
#include <functional>
#include <vector>
#include <string>

void root_exists(const std::filesystem::path &node);

void discover_source_files(
    const std::filesystem::path &node,
    std::vector<std::filesystem::path> &path_vector,
    const std::function<bool(const std::filesystem::path &ext)> &is_supported
);

std::string read_file(const std::filesystem::path &p);

std::unordered_map<std::string, std::string> load_env(const std::filesystem::path &file);

std::string get_required_env_str(const std::string &key, const std::unordered_map<std::string, std::string> &env);

int get_required_env_int(const std::string &key, const std::unordered_map<std::string, std::string> &env);

#endif //SEMANTIC_CODE_RESEARCH_FILE_ITERATOR_H
