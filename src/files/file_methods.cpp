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
    const std::filesystem::path& node,
    std::vector<std::filesystem::path>& path_vector,
    const std::function<bool(const std::filesystem::path& ext)>& is_supported
) {
    namespace fs = std::filesystem;

    if (fs::is_directory(node) && !fs::is_symlink(node)) {
        for (const auto& child : fs::directory_iterator(
                 node, fs::directory_options::skip_permission_denied)) {
            discover_source_files(child.path(), path_vector, is_supported);
                 }
    }
    else if (fs::is_regular_file(node)) {
        if (is_supported(node.extension())) {
            path_vector.push_back(node);
        }
    }
}

/// Read the file specified and return the content as string.
std::string read_file(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

#endif