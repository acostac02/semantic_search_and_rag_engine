//
// Created by arisu on 14/12/2026.
//
#ifndef DISCOVER_SOURCE_FILES
#define DISCOVER_SOURCE_FILES

#include "file_methods.h"

#include <vector>
#include <filesystem>
#include <fstream>

namespace {
    std::vector<std::string> supported_extensions = {".c", ".cpp", ".h", ".hpp"};

    /**
     * @brief Check if an extension is supported by checking in the supported extensions list.
     *
     * @param founded the founded extension
     * @return true if the extension is supported
     */
    bool is_supported_extension(const std::string &founded) {
        for (const auto &supported_extension : supported_extensions) {
            if (founded == supported_extension) {
                return true;
            }
        }
        return false;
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
 * @param node_path actual iteration node, could be a file or a directory.
 * @param path_vector vector containing all the supported file paths.
 */
void discover_source_files(
    const std::filesystem::path& node_path,
    std::vector<std::filesystem::path> &path_vector
    ) {

    if (!std::filesystem::exists(node_path)) {
        throw std::invalid_argument("The root path does not exist.");
    }

    //If is not a directory, check if it's a file with a valid extension
    if (is_directory(node_path) && !std::filesystem::is_symlink(node_path)) {
        for (const auto &child : std::filesystem::recursive_directory_iterator(
            node_path,
            std::filesystem::directory_options::skip_permission_denied)
            ) {
            discover_source_files(child.path(), path_vector);
        }
    }

    else if (is_regular_file(node_path)) {
        if (is_directory(node_path.extension())) {
            path_vector.push_back(node_path);
        }
    }
    //end of scope
}

std::string read_file(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

#endif