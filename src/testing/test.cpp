//
// Created by arisu on 16/12/2026.
//

#include <cstdint>
#include <vector>

class Test {
    public:

    Test();

    static bool testA(const int x, const int y) {
       return x == y;
    }

    void foo();

    int bar() {
        return num_;
    }

    void testAnnidatedFn() {
        int x = bar();
    }

private:
    int num_;
    std::vector<uint8_t> numbers_;
    int *private_ptr_;
};
