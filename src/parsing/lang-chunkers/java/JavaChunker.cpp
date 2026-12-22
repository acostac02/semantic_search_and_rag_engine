//
// Created by arisu on 15/12/2026.
//

#include "JavaChunker.h"

#include <filesystem>
#include <vector>

#include "../../IChunker.h"
#include "parsing/ts_wrapper.h"
#include "tree_sitter/api.h"

namespace {
    void visit(
       const TSNode &node,
       const std::string &content,
       const std::filesystem::path &path,
       std::vector<Chunk> &chunks,
       const std::string &current_scope = ""
   ) {
        const std::string_view type = ts_node_type(node);
        std::string next_scope = current_scope;

        
    }
}

JavaChunker::JavaChunker(const TSLanguage *language)
    : parser_(setup_parser(language)){
}

std::vector<Chunk> JavaChunker::getChunks(const std::filesystem::path &path, const std::string &content) {
    std::vector<Chunk> chunks;

    TreePtr tree = get_tree(parser_.get(), content);
    TSNode root = ts_tree_root_node(tree.get());
    visit(root, content, path, chunks);

    return chunks;
}

