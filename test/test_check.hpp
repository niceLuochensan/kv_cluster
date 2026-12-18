#ifndef TEST_CHECK_HPP
#define TEST_CHECK_HPP

#include <cstdio>
#include <cstddef>

namespace test {
    inline std::size_t g_checks = 0;
    inline std::size_t g_fails = 0;

    inline void report(const char* file, int line, bool ok, const char* msg) {
        ++g_checks;
        if(!ok) {
            ++g_fails;
            std::fprintf(stderr, "%s:%d: %s\n", file, line, msg);
        }
    }
    
    inline int summary() {
        if (g_checks == 0) {
            std::fprintf(stderr, "FAILED: no checks ran\n");
            return 1;
        }
        if (g_fails != 0) {
            std::fprintf(stderr, "FAILED: %zu/%zu checks failed\n", g_fails, g_checks);
            return 1;
        }
        std::fprintf(stderr, "PASSED: %zu checks\n", g_checks);
        return 0;
    }
}//namespace test

#define TEST_CHECK(expr) do {::test::report(__FILE__, __LINE__, (expr), #expr);} while(0)

#endif  // TEST_CHECK_HPP