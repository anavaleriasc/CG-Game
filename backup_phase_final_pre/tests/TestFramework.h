#pragma once

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace pawtest {

struct TestCase {
    std::string name;
    void (*fn)(bool& failed);
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> cases;
    return cases;
}

struct Registrar {
    Registrar(const char* name, void (*fn)(bool&)) {
        registry().push_back(TestCase{name, fn});
    }
};

inline void reportFailure(const char* file, int line, const char* expr, bool& failed) {
    failed = true;
    std::cerr << "  [FALHA] " << file << ":" << line << " -> " << expr << "\n";
}

inline void reportNearFailure(
    const char* file,
    int line,
    const char* exprA,
    const char* exprB,
    double a,
    double b,
    double eps,
    bool& failed
) {
    failed = true;
    std::cerr << "  [FALHA] " << file << ":" << line
              << " -> |" << exprA << " (" << a << ") - "
              << exprB << " (" << b << ")| > " << eps << "\n";
}

} // namespace pawtest

#define PAW_TEST(TestName)                                                      \
    static void TestName##_impl(bool& pawTestFailed_);                          \
    static pawtest::Registrar TestName##_reg(#TestName, &TestName##_impl);      \
    static void TestName##_impl(bool& pawTestFailed_)

#define PAW_EXPECT_TRUE(cond)                                                   \
    do {                                                                        \
        if (!(cond)) {                                                          \
            pawtest::reportFailure(__FILE__, __LINE__, #cond, pawTestFailed_);  \
        }                                                                       \
    } while (0)

#define PAW_EXPECT_FALSE(cond)                                                  \
    do {                                                                        \
        if ((cond)) {                                                           \
            pawtest::reportFailure(__FILE__, __LINE__, "!(" #cond ")", pawTestFailed_); \
        }                                                                       \
    } while (0)

#define PAW_EXPECT_EQ(a, b)                                                     \
    do {                                                                        \
        if (!((a) == (b))) {                                                    \
            pawtest::reportFailure(__FILE__, __LINE__, #a " == " #b, pawTestFailed_); \
        }                                                                       \
    } while (0)

#define PAW_EXPECT_NEAR(a, b, eps)                                              \
    do {                                                                        \
        const double pawValA_ = static_cast<double>(a);                         \
        const double pawValB_ = static_cast<double>(b);                         \
        const double pawEps_ = static_cast<double>(eps);                        \
        if (std::fabs(pawValA_ - pawValB_) > pawEps_) {                         \
            pawtest::reportNearFailure(                                         \
                __FILE__, __LINE__, #a, #b, pawValA_, pawValB_, pawEps_, pawTestFailed_ \
            );                                                                  \
        }                                                                       \
    } while (0)
