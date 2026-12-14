//
// Created by arisu on 14/12/2026.
//

#include "chunker.h"

#include <array>
#include <algorithm>

#include "ts_wrapper.hpp"
#include <tree_sitter/api.h>

namespace {
    constexpr std::array<std::string_view, 3> kDeclaratorWrappers = {
        "function_declarator",
        "pointer_declarator",
        "reference_declarator"
    };

    bool is_declarator_wrapper(std::string_view type) {
        return std::find(kDeclaratorWrappers.begin(),
                         kDeclaratorWrappers.end(), type) != kDeclaratorWrappers.end();
    }

    /**
     * @brief Represents the simple name and the qualified name of a function.
     */
    struct Function_names {
        std::string_view name; //ex. print
        std::string_view qualified_name; //ex. printer::print
    };

    /**
     * @brief Concat the current scope with the entity name.
     *
     * @param scope Accumulated context  from namespaces and parent classes.
     * @param name Current element name.
     * @return the complete qualified name.
     */
    std::string make_qualified(const std::string_view scope, const std::string_view name) {
        if (scope.empty()) return std::string(name);
        if (name.find("::") != std::string_view::npos) {
            return std::string(scope) + "::" + std::string(name);
        }
        return std::string(scope) + "::" + std::string(name);
    }

    /**
     * @brief Extracts the code portion corresponding to a Tree-sitter node.
     * @return std::string_view on the original source (zero-copy), empty if the node is null.
     */
    std::string_view node_text(const TSNode &node, const std::string_view source) {
        if (ts_node_is_null(node)) return "";
        const uint32_t start = ts_node_start_byte(node);
        const uint32_t end = ts_node_end_byte(node);
        return source.substr(start, end - start);
    }

    /**
     * @brief Extract "name" field from nodes such as "class_specifier" or "struct_specifier".
     */
    std::string_view extract_type_name(TSNode node, const std::string_view source) {
        TSNode name_node = ts_node_child_by_field_name(node, "name", 4);
        return node_text(name_node, source);
    }

    /**
     * @brief Navigates trough inner declarators (ptrs, references, parameters) till the identifier.
     * @param fn_node Node of function_definition or declaration type.
     * @param source Complete source code of the file.
     * @return The couple {name, qualified name} or empty strings if the function is invalid.
     */
    Function_names extract_fn_names(TSNode fn_node, const std::string_view source) {
        TSNode curr = ts_node_child_by_field_name(fn_node, "declarator", 10);

        while (!ts_node_is_null(curr)) {
            const std::string_view type = ts_node_type(curr);

            if (is_declarator_wrapper(type)) {
                curr = ts_node_child_by_field_name(curr, "declarator", 10);
                continue;
            }

            if (type == "qualified_identifier") {
                std::string_view q_name = node_text(curr, source);

                TSNode name_node = ts_node_child_by_field_name(curr, "name", 4);
                std::string_view s_name = node_text(name_node, source);

                return {s_name, q_name};
            }

            if (type == "identifier" ||
                type == "field_identifier" ||
                type == "operator_name" ||
                type == "destructor_name") {
                const std::string_view s_name = node_text(curr, source);
                return {s_name, s_name};
            }

            curr = ts_node_child_by_field_name(curr, "declarator", 10);
        }

        return {};
    }

    /**
     * @brief Recursively visit the AST extracting chunks of classes, struct and functions.
     *
     * @param node Current node in the tree.
     * @param content Textual content of the source file.
     * @param path Path of the analyzed source file.
     * @param chunks Output vector where extracted chunks are accumulated.
     * @param current_scope Hierarchic scope inherited from parent nodes (ns / classes).
     */
    void visit(
        const TSNode &node,
        const std::string &content,
        const std::filesystem::path &path,
        std::vector<Chunk> &chunks,
        const std::string &current_scope = ""
    ) {
        const std::string_view type = ts_node_type(node);
        std::string next_scope = current_scope;

        if (type == "namespace_definition") {
            const std::string_view ns_name = extract_type_name(node, content);
            if (!ns_name.empty()) {
                next_scope = make_qualified(current_scope, ns_name);
            }
        }

        else if (type == "function_definition") {
            const Function_names fn = extract_fn_names(node, content);

            if(!fn.name.empty())
            {
                std::string q_name = make_qualified(current_scope, fn.qualified_name);

                chunks.push_back(Chunk{
                    path,
                    ChunkKind::Function,
                    std::string(fn.name),
                    std::move(q_name),
                    ts_node_start_byte(node),
                    ts_node_end_byte(node),
                    ts_node_start_point(node).row + 1,
                    ts_node_end_point(node).row + 1,
                    std::string(node_text(node, content))
                });
            }
        }

        //function declaration
        else if (type == "declaration" || type == "field_declaration") {

            const Function_names fn = extract_fn_names(node, content);
            if (!fn.name.empty()) {
                std::string q_name = make_qualified(current_scope, fn.qualified_name);

                chunks.push_back(Chunk{
                    path,
                    ChunkKind::Declaration,
                    std::string(fn.name),
                    std::move(q_name),
                    ts_node_start_byte(node),
                    ts_node_end_byte(node),
                    ts_node_start_point(node).row + 1,
                    ts_node_end_point(node).row + 1,
                    std::string(node_text(node, content))
                });
            }
        }

        //classes and structs
        else if (type == "class_specifier" || type == "struct_specifier") {
            std::string_view class_name = extract_type_name(node, content);

            TSNode body = ts_node_child_by_field_name(node, "body", 4);
            if (!class_name.empty() && !ts_node_is_null(body)) {
                std::string q_name = make_qualified(current_scope, class_name);

                chunks.push_back(Chunk{
                path,
                ChunkKind::Class,
                std::string(class_name),
                q_name,
                ts_node_start_byte(node),
                ts_node_end_byte(node),
                ts_node_start_point(node).row + 1,
                ts_node_end_point(node).row + 1,
                std::string(node_text(node, content))
            });

                next_scope = std::move(q_name);
            }
        }

        uint32_t count = ts_node_named_child_count(node);

        for (uint32_t i = 0; i < count; i++) {
            visit(ts_node_named_child(node, i), content, path, chunks, next_scope);
        }
    }
}

Chunker::Chunker(const TSLanguage *language)
    : parser(setup_parser(language)) {
}

/**
 * @brief Extract chunks from a source code file.
 * The function takes the file path and content, build the tree and visit it from the root.
 * By calling the function visit(), every node is checked and if is a class, function or struct the chunk
 * is created and added to the vector.
 *
 * @param path Source file path.
 * @param content Source file code content.
 * @return The build chunk list (as a vector).
 */
std::vector<Chunk> Chunker::getChunks(const std::filesystem::path &path, std::string &content) {
    std::vector<Chunk> chunks;

    TreePtr tree = get_tree(parser.get(), content);
    TSNode root = ts_tree_root_node(tree.get());
    visit(root, content, path, chunks);

    return chunks;
}
