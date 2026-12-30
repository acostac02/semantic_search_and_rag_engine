//
// Created by arisu on 14/12/2026.
//

#include "CppChunker.h"

#include <array>
#include <vector>
#include <algorithm>
#include <optional>
#include <regex>
#include <algorithm>
#include <iostream>

#include "../../chunk.h"
#include "../../ts_wrapper.h"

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
    std::string make_qualified(std::string_view scope, std::string_view name) {
        if (scope.empty()) return std::string(name);
        if (name.size() > scope.size() + 2 &&
            name.substr(0, scope.size()) == scope &&
            name.substr(scope.size(), 2) == "::")
            return std::string(name);    //already qualified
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
        bool is_function = false;

        while (!ts_node_is_null(curr)) {
            const std::string_view type = ts_node_type(curr);

            if (type == "function_declarator") is_function = true;

            if (is_declarator_wrapper(type)) {
                curr = ts_node_child_by_field_name(curr, "declarator", 10);
                continue;
            }

            if (!is_function) return {};

            if (type == "qualified_identifier") {
                TSNode name_node = ts_node_child_by_field_name(curr, "name", 4);
                return {node_text(name_node, source), node_text(curr, source)};
            }

            if (type == "identifier" || type == "field_identifier" ||
                type == "operator_name" || type == "destructor_name") {
                const auto s = node_text(curr, source);
                return {s, s};
            }
            return {};
        }
        return {};
    }

    using ByteRange = std::pair<uint32_t, uint32_t>;

    /**
     * Verify if the node is a function definition, if true, get the body start and end (byte pos) and
     * add to the out vector.
     * If the actual node is not a function definition, recursively call the same function.
     *
     * @param node actual visited node
     * @param out vector of {float, float} representing
     */
    void collect_body_ranges(const TSNode &node, std::vector<ByteRange> &out) {
        if (std::string_view(ts_node_type(node)) == "function_definition") {
            TSNode body = ts_node_child_by_field_name(node, "body", 4);
            // elide only real bodies, not "= default" / "= delete"
            if (!ts_node_is_null(body) &&
                std::string_view(ts_node_type(body)) == "compound_statement") {
                out.emplace_back(ts_node_start_byte(body), ts_node_end_byte(body));
            }
            return;
        }
        const uint32_t n = ts_node_named_child_count(node);
        for (uint32_t i = 0; i < n; ++i)
            collect_body_ranges(ts_node_named_child(node, i), out);
    }

    /**
     * Builds a "skeleton" of a class or struct: the full declaration text with every function body
     * replaced by the placeholder "{ ... }".
     *
     * Body ranges are collected via collect_body_ranges(), then the original text is copied piece by
     * piece, skipping each body and emitting the placeholder in its place. Everything else (bases, fields,
     * method signatures, pure declarations, "= default" / "= delete") is kept as is.
     *
     * Example:
     *   input:   class A { int x; void f() { x++; } void g(); };
     *   output:  class A { int x; void f() { ... } void g(); };
     *
     * @param node    class_specifier / struct_specifier node to summarize
     * @param content full source text of the file the node belongs to (byte
     *                offsets from tree-sitter refer to this buffer, not to the
     *                class text alone)
     * @return the class text with all function bodies elided
     */
    std::string class_skeleton(const TSNode &node, const std::string &content) {
        std::vector<ByteRange> ranges;
        collect_body_ranges(node, ranges); // DFS in order, so already sorted

        const uint32_t end = ts_node_end_byte(node);
        uint32_t pos = ts_node_start_byte(node);
        std::string out;
        for (auto [b, e]: ranges) {
            out.append(content, pos, b - pos);
            out += "{ ... }";
            pos = e;
        }
        out.append(content, pos, end - pos);
        return out;
    }

    std::string_view trim_ws(std::string_view s) {
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
            s.remove_prefix(1);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
            s.remove_suffix(1);
        return s;
    }

    bool is_screaming_snake(const std::string_view s) {
        if (s.size() < 2 || s.front() < 'A' || s.front() > 'Z') return false;
        for (const char c: s) {
            const bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
            if (!ok) return false;
        }
        return true;
    }

    bool ends_with(const std::string_view s, const std::string_view suffix) {
        return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
    }

    /**
     * Drops // and block comments so the format check sees the macro value, not the trailing note.
     * The chunk text keeps the original line, comment included.
     */
    std::string strip_macro_comments(const std::string_view raw) {
        std::string out;
        out.reserve(raw.size());
        bool in_string = false;
        bool in_char = false;

        for (size_t i = 0; i < raw.size(); ++i) {
            const char c = raw[i];
            if (!in_string && !in_char && c == '/' && i + 1 < raw.size() && raw[i + 1] == '/')
                break;
            if (!in_string && !in_char && c == '/' && i + 1 < raw.size() && raw[i + 1] == '*') {
                i += 2;
                while (i + 1 < raw.size() && !(raw[i] == '*' && raw[i + 1] == '/')) ++i;
                if (i + 1 < raw.size()) ++i;
                continue;
            }
            if (c == '\\' && (in_string || in_char) && i + 1 < raw.size()) {
                out.push_back(c);
                out.push_back(raw[++i]);
                continue;
            }
            if (c == '"' && !in_char) in_string = !in_string;
            else if (c == '\'' && !in_string) in_char = !in_char;
            out.push_back(c);
        }
        return out;
    }

    bool parens_wrap_whole(const std::string_view s) {
        if (s.size() < 2 || s.front() != '(' || s.back() != ')') return false;
        int depth = 0;
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '(') ++depth;
            else if (s[i] == ')') --depth;
            if (depth == 0 && i + 1 != s.size()) return false;
            if (depth < 0) return false;
        }
        return depth == 0;
    }

    std::string_view strip_wrapping_parens(std::string_view s) {
        s = trim_ws(s);
        while (parens_wrap_whole(s))
            s = trim_ws(s.substr(1, s.size() - 2));
        return s;
    }

    bool is_string_or_char_literal(std::string_view s) {
        if (s.starts_with("u8")) s.remove_prefix(2);
        else if (!s.empty() && (s.front() == 'u' || s.front() == 'U' || s.front() == 'L'))
            s.remove_prefix(1);
        if (s.size() < 2) return false;
        const char q = s.front();
        return (q == '"' || q == '\'') && s.back() == q;
    }

    bool is_header_guard(const std::string_view name, const std::string_view value) {
        const bool guard_name = ends_with(name, "_H") || ends_with(name, "_HPP")
                                || ends_with(name, "_H_") || ends_with(name, "_HPP_");
        return guard_name && (value.empty() || value == "1");
    }

    /**
     * Constant expression: numbers, SCREAMING_SNAKE names, and arithmetic/bitwise operators.
     * Lowercase names and any other token fail the check, which drops function-like bodies
     * and code pasted into a #define.
     */
    bool is_constant_expression(const std::string_view v) {
        size_t i = 0;
        bool saw_value = false;

        auto skip_ws = [&] {
            while (i < v.size() && (v[i] == ' ' || v[i] == '\t')) ++i;
        };

        while (true) {
            skip_ws();
            if (i >= v.size()) break;
            const char c = v[i];

            if (c == '(' || c == ')' || c == '+' || c == '-' || c == '~' || c == '/' || c == '%'
                || c == '|' || c == '&' || c == '^' || c == '*') {
                ++i;
                continue;
            }
            if ((c == '<' || c == '>') && i + 1 < v.size() && v[i + 1] == c) {
                i += 2;
                continue;
            }
            if (c >= '0' && c <= '9') {
                saw_value = true;
                if (c == '0' && i + 1 < v.size() && (v[i + 1] == 'x' || v[i + 1] == 'X')) {
                    i += 2;
                    const size_t hex = i;
                    while (i < v.size()) {
                        const char h = v[i];
                        const bool hex_digit = (h >= '0' && h <= '9') || (h >= 'a' && h <= 'f')
                                               || (h >= 'A' && h <= 'F');
                        if (!hex_digit) break;
                        ++i;
                    }
                    if (i == hex) return false;
                } else {
                    while (i < v.size() && v[i] >= '0' && v[i] <= '9') ++i;
                    if (i < v.size() && v[i] == '.') {
                        ++i;
                        while (i < v.size() && v[i] >= '0' && v[i] <= '9') ++i;
                    }
                    if (i < v.size() && (v[i] == 'e' || v[i] == 'E')) {
                        ++i;
                        if (i < v.size() && (v[i] == '+' || v[i] == '-')) ++i;
                        const size_t exp = i;
                        while (i < v.size() && v[i] >= '0' && v[i] <= '9') ++i;
                        if (i == exp) return false;
                    }
                }
                while (i < v.size()) {
                    const char suf = v[i];
                    const bool suffix = suf == 'u' || suf == 'U' || suf == 'l' || suf == 'L'
                                        || suf == 'f' || suf == 'F' || suf == 'z' || suf == 'Z';
                    if (!suffix) break;
                    ++i;
                }
                continue;
            }
            if ((c >= 'A' && c <= 'Z') || c == '_') {
                saw_value = true;
                ++i;
                while (i < v.size()) {
                    const char n = v[i];
                    const bool ident = (n >= 'A' && n <= 'Z') || (n >= '0' && n <= '9') || n == '_';
                    if (!ident) break;
                    ++i;
                }
                continue;
            }
            return false;
        }
        return saw_value;
    }

    /**
     * Object-like constant macros only, e.g. #define MAX_RETRIES 3.
     * Empty defines, include guards, and anything that is not a literal or a constant expression are dropped.
     */
    std::optional<std::string_view> constant_macro_name(const TSNode &node, const std::string_view source) {
        const TSNode name_node = ts_node_child_by_field_name(node, "name", 4);
        const std::string_view name = node_text(name_node, source);
        if (!is_screaming_snake(name)) return std::nullopt;

        const TSNode value_node = ts_node_child_by_field_name(node, "value", 5);
        if (ts_node_is_null(value_node)) return std::nullopt;

        const std::string stripped = strip_macro_comments(node_text(value_node, source));
        if (stripped.find('\\') != std::string::npos || stripped.find('\n') != std::string::npos)
            return std::nullopt;

        const std::string_view value = strip_wrapping_parens(stripped);
        if (value.empty() || is_header_guard(name, value)) return std::nullopt;
        if (is_string_or_char_literal(value) || is_screaming_snake(value) || is_constant_expression(value))
            return name;
        return std::nullopt;
    }

    constexpr std::array<std::string_view, 4> kDataDeclaratorWrappers = {
        "pointer_declarator",
        "reference_declarator",
        "array_declarator",
        "parenthesized_declarator"
    };

    bool is_data_declarator_wrapper(const std::string_view type) {
        return std::find(kDataDeclaratorWrappers.begin(), kDataDeclaratorWrappers.end(), type)
               != kDataDeclaratorWrappers.end();
    }

    TSNode declarator_child(const TSNode &node) {
        TSNode next = ts_node_child_by_field_name(node, "declarator", 10);
        if (!ts_node_is_null(next)) return next;
        if (ts_node_named_child_count(node) == 1) return ts_node_named_child(node, 0);
        return TSNode{};
    }

    /**
     * Name of a data declarator. Function declarators are rejected so prototypes stay declarations.
     */
    Function_names data_declarator_name(TSNode declarator, const std::string_view source) {
        TSNode curr = declarator;
        while (!ts_node_is_null(curr)) {
            const std::string_view type = ts_node_type(curr);
            if (type == "function_declarator" || type == "init_declarator") {
                if (type == "function_declarator") return {};
                curr = declarator_child(curr);
                continue;
            }
            if (is_data_declarator_wrapper(type)) {
                curr = declarator_child(curr);
                continue;
            }
            if (type == "qualified_identifier") {
                const TSNode name_node = ts_node_child_by_field_name(curr, "name", 4);
                return {node_text(name_node, source), node_text(curr, source)};
            }
            if (type == "identifier" || type == "field_identifier") {
                const auto s = node_text(curr, source);
                return {s, s};
            }
            return {};
        }
        return {};
    }

    bool declarator_has_initializer(const TSNode &decl, const uint32_t declarator_index) {
        const TSNode child = ts_node_child(decl, declarator_index);
        if (std::string_view(ts_node_type(child)) == "init_declarator") return true;

        const uint32_t n = ts_node_child_count(decl);
        for (uint32_t j = declarator_index + 1; j < n; ++j) {
            const char *field = ts_node_field_name_for_child(decl, j);
            if (field && std::string_view(field) == "declarator") break;
            if (field && std::string_view(field) == "default_value") return true;
        }
        return false;
    }

    /**
     * Initialized data declarations only. A later assignment is not a definition and is ignored;
     * those live in function bodies, which this visitor does not enter.
     */
    std::vector<Function_names> defined_variables(const TSNode &decl, const std::string_view source) {
        std::vector<Function_names> vars;
        const uint32_t n = ts_node_child_count(decl);
        for (uint32_t i = 0; i < n; ++i) {
            const char *field = ts_node_field_name_for_child(decl, i);
            if (!field || std::string_view(field) != "declarator") continue;
            if (!declarator_has_initializer(decl, i)) continue;

            const Function_names names = data_declarator_name(ts_node_child(decl, i), source);
            if (!names.name.empty()) vars.push_back(names);
        }
        return vars;
    }

    void add_chunk(
        std::vector<Chunk> &chunks,
        const std::filesystem::path &path,
        const ChunkKind kind,
        std::string name,
        std::string qualified_name,
        const TSNode &node,
        std::string text
    ) {
        chunks.push_back(Chunk{
            path,
            kind,
            std::move(name),
            std::move(qualified_name),
            ts_node_start_byte(node),
            ts_node_end_byte(node),
            ts_node_start_point(node).row + 1,
            ts_node_end_point(node).row + 1,
            std::move(text)
        });
    }

    /**
     * @brief Recursively visit the AST extracting chunks of classes, structs, functions,
     * initialized variable definitions, and constant-like macros.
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
        } else if (type == "preproc_def") {
            if (const std::optional<std::string_view> macro = constant_macro_name(node, content)) {
                add_chunk(chunks, path, ChunkKind::Macro,
                          std::string(*macro), std::string(*macro),
                          node, std::string(node_text(node, content)));
            }
            return;
        } else if (type == "function_definition") {
            const Function_names fn = extract_fn_names(node, content);

            if (!fn.name.empty()) {
                add_chunk(chunks, path, ChunkKind::Function,
                          std::string(fn.name),
                          make_qualified(current_scope, fn.qualified_name),
                          node, std::string(node_text(node, content)));
                return;
            }
        }

        // Function prototypes, and variable definitions that carry an initializer.
        // Assignments are not visited: they sit in function bodies, and a definition without
        // an initializer has no value to retrieve.
        else if (type == "declaration" || type == "field_declaration") {
            const Function_names fn = extract_fn_names(node, content);
            if (!fn.name.empty()) {
                add_chunk(chunks, path, ChunkKind::Declaration,
                          std::string(fn.name),
                          make_qualified(current_scope, fn.qualified_name),
                          node, std::string(node_text(node, content)));
                return;
            }

            for (const Function_names &var: defined_variables(node, content)) {
                add_chunk(chunks, path, ChunkKind::Variable,
                          std::string(var.name),
                          make_qualified(current_scope, var.qualified_name),
                          node, std::string(node_text(node, content)));
            }

            // A declaration can introduce a type (`struct S { ... } s = {};`).
            // Walk only that type. The initializer is not visited, so assignments and
            // local declarations inside a lambda stay out of the index.
            const uint32_t nested = ts_node_named_child_count(node);
            for (uint32_t i = 0; i < nested; ++i) {
                const TSNode child = ts_node_named_child(node, i);
                const std::string_view child_type = ts_node_type(child);
                if (child_type == "class_specifier" || child_type == "struct_specifier"
                    || child_type == "union_specifier" || child_type == "enum_specifier") {
                    visit(child, content, path, chunks, next_scope);
                }
            }
            return;
        }

        //classes and structs
        else if (type == "class_specifier" || type == "struct_specifier") {
            std::string_view class_name = extract_type_name(node, content);

            TSNode body = ts_node_child_by_field_name(node, "body", 4);
            if (!class_name.empty() && !ts_node_is_null(body)) {
                std::string q_name = make_qualified(current_scope, class_name);

                add_chunk(chunks, path, ChunkKind::Class,
                          std::string(class_name), q_name,
                          node, class_skeleton(node, content));

                next_scope = std::move(q_name);
            }
        }

        uint32_t count = ts_node_named_child_count(node);

        for (uint32_t i = 0; i < count; i++) {
            visit(ts_node_named_child(node, i), content, path, chunks, next_scope);
        }
    }

    // Replaces preprocessor conditionals with whitespace so the parser sees a single, valid translation unit.
    // Chars are replaced with spaces to preserve line numbers and byte offsets for the chunks.
    std::string blank_conditionals(std::string s) {
    static const std::regex re(R"(^[ \t]*#[ \t]*(if|ifdef|ifndef|elif|else|endif)\b)");

    for (size_t start = 0; start < s.size(); ) {
        size_t end = s.find('\n', start);
        if (end == std::string::npos) end = s.size();

        if (std::regex_search(s.begin() + start, s.begin() + end, re)) {
            std::fill(s.begin() + start, s.begin() + end, ' ');
        }
        start = end + 1;
    }
    return s;
}
}

CppChunker::CppChunker(const TSLanguage *language)
    : parser_(setup_parser(language)) {
}

/**
 * @brief Extract chunks from a source code file.
 * The function takes the file path and content, build the tree and visit it from the root.
 * By calling the function visit(), every node is checked and if it is a class, function, struct,
 * initialized variable, or constant macro the chunk is created and added to the vector.
 *
 * @param path Source file path.
 * @param content Source file code content.
 * @return The build chunk list (as a vector).
 */
std::vector<Chunk> CppChunker::getChunks(const std::filesystem::path &path, const std::string &content) {
    std::vector<Chunk> chunks;

    TreePtr tree = get_tree(parser_.get(), content);

    if (ts_node_has_error(ts_tree_root_node(tree.get()))) {
        std::cerr << "[PARSER] fallback for " << path << "\n";
        tree = get_tree(parser_.get(), blank_conditionals(content));
    }

    TSNode root = ts_tree_root_node(tree.get());
    visit(root, content, path, chunks);

    return chunks;
}
