//
// Created by arisu on 14/12/2026.
//
#ifndef DISCOVER_SOURCE_FILES
#define DISCOVER_SOURCE_FILES

#include "file_methods.h"

#include <vector>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>

namespace {

    bool is_useless_file(const std::filesystem::path &file) {
    const std::string s = "_" + file.stem().string() + "_";

    if (s.find("_test_") != std::string::npos ||
        s.find("_tests_") != std::string::npos ||
        s == "_testutil_" ||
        s == "_testharness_") {
        return true;
    }

    for (const auto &part : file.parent_path()) {
    const std::string dir = part.string();

    if (dir == "test" || dir == "tests" || dir == "benchmarks" ||
        dir == "third_party" || dir == "CMakeFiles" || dir == "_deps" ||
        dir == "out" || dir.starts_with("build") ||
        dir.starts_with("cmake-build-") ||
        (dir.size() > 1 && dir[0] == '.' && dir != "..")) {
        return true;
    }
}

    return false;
}
}

/// Check if the project root exist
void root_exists(const std::filesystem::path &node) {
    if (!std::filesystem::exists(node)) {
        throw std::invalid_argument("The path does not exist.");
    }
}

/**
 * @brief Discover and add source files to the specified vector.
 * From the first specified node (usually the project root), if it's a directory, recursively call
 * the function to its children.
 * For each iteration, if the actual node is a file, check if it has  a supported extension and add the
 * path to the path_vector.
 * The check on the symlink avoid infinite loops (link that points to an ancestor)
 *
 * @param node actual iteration node, could be a file or a directory.
 * @param path_vector vector containing all the supported file paths.
 */
void discover_source_files(
    const std::filesystem::path &node,
    std::vector<std::filesystem::path> &path_vector,
    const std::function<bool(const std::filesystem::path &ext)> &is_supported
) {
    namespace fs = std::filesystem;

    if (fs::is_directory(node) && !fs::is_symlink(node)) {
        for (const auto &child: fs::directory_iterator(
                 node, fs::directory_options::skip_permission_denied)) {
            discover_source_files(child.path(), path_vector, is_supported);
        }
    } else if (fs::is_regular_file(node)) {
        if (is_supported(node.extension()) && !is_useless_file(node)) {
            path_vector.push_back(node);
        }
    }
}

/// Read the file specified and return the content as string.
std::string read_file(const std::filesystem::path &p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::unordered_map<std::string, std::string> load_env(const std::filesystem::path &file) {
    std::unordered_map<std::string, std::string> env;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        if (val.size() >= 2 && val.front() == '"' && val.back() == '"')
            val = val.substr(1, val.size() - 2);
        if (!val.empty() && val.back() == '\r') val.pop_back();
        env[key] = val;
    }
    return env;
}

std::string get_required_env_str(const std::string &key, const std::unordered_map<std::string, std::string> &env) {
    if (auto it = env.find(key); it != env.end() && !it->second.empty()) {
        return it->second;
    }
    throw std::runtime_error("Missing required env var: " + key);
}

int get_required_env_int(const std::string &key,
                         const std::unordered_map<std::string, std::string> &env
) {
    const std::string val = get_required_env_str(key, env);

    try {
        size_t pos = 0;
        int result = std::stoi(val, &pos);

        if (pos != val.size()) {
            throw std::invalid_argument("Trailing characters");
        }
        return result;
    } catch (const std::exception &) {
        throw std::runtime_error("Invalid integer for env var '" + key + "': " + val);
    }
}

#endif
