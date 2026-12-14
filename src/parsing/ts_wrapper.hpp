#pragma once

#include <stdexcept>
#include <memory>
#include <tree_sitter/api.h>

#include "../../cmake-build-debug/_deps/tree-sitter-src/lib/src/tree.h"

//PARSER

/**
 * @brief Custom deleter for TSParser to enable RAII management via std::unique_ptr.
 */
struct ParserDeleter {
    void operator()(TSParser *p) const { ts_parser_delete(p); }
};

using ParserPtr = std::unique_ptr<TSParser, ParserDeleter>;

/**
 * @brief Builds and configures a Tree-sitter parser for the specified language.
 *
 * @param language Pointer to the compiled TSLanguage grammar.
 *
 * @return A RAII-managed ParserPtr ready to parse source code.
 *
 * @throws std::invalid_argument If language is null.
 * @throws std::runtime_error If parser allocation fails or the language ABI is incompatible.
 */
inline ParserPtr setup_parser(const TSLanguage *language) {
    if (!language) {
        throw std::invalid_argument("setup_parser: language is null");
    }

    ParserPtr parser{ts_parser_new()};
    if (!parser) {
        throw std::runtime_error("ts_parser_new() returned null");
    }

    if (!ts_parser_set_language(parser.get(), language)) {
        throw std::runtime_error("ts_parser_set_language() failed: incompatible language ABI");
    }

    return parser;
}

//TREE

/**
 * @brief Custom deleter for TSTree to enable RAII management via std::unique_ptr.
 */
struct TreeDeleter {
    void operator()(TSTree *t) const { ts_tree_delete(t); };
};

using TreePtr = std::unique_ptr<TSTree, TreeDeleter>;

/**
 * @brief Parses a source code string into a concrete syntax tree (CST).
 *
 * @param parser Pointer to an initialized TSParser instance.
 * @param text   The source code content to parse.
 *
 * @return A RAII-managed TreePtr representing the parsed syntax tree.
 *
 * @throws std::invalid_argument If parser is null.
 * @throws std::runtime_error If parsing fails (e.g., timeout, cancellation, or missing language).
 */
inline TreePtr get_tree(TSParser* parser, const std::string &text) {

    if (!parser) {
        throw std::invalid_argument("get_tree: parser is null");
    }

    TreePtr tree{ts_parser_parse_string(
        parser, nullptr, text.data(), static_cast<uint32_t>(text.size()))};

    if (!tree) throw std::runtime_error("get_tree: parse failed");
    return tree;
}

//TREE CURSOR (not actually used)
class TreeCursor {
public:
    explicit TreeCursor(TSNode root) : cursor_(ts_tree_cursor_new(root)) {}
    ~TreeCursor() { ts_tree_cursor_delete(&cursor_); }

    TreeCursor(const TreeCursor&) = delete;
    TreeCursor& operator=(const TreeCursor&) = delete;

    TSTreeCursor* get() { return &cursor_; }

private:
    TSTreeCursor cursor_;
};