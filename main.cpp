#include "src/parsing/ts_wrapper.hpp"
#include <iostream>

#include <tree_sitter/api.h>

extern "C" const TSLanguage *tree_sitter_cpp();


int main() {
    const std::string source = R"cpp(
class Storage {
public:
    std::string name;
    std::vector<std::string> products;

    void addProduct(std::string name) {
        products.push_back(name);
    }

    size_t count() const { return products.size(); }

    void clear();
};

void Storage::clear() { products.clear(); }
)cpp";

    try {
        auto parser = setup_parser(tree_sitter_cpp());
        auto tree = get_tree(parser.get(), source);
    } catch (const std::exception &e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
