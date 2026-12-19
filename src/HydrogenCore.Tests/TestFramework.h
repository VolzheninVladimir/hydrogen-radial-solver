#pragma once

#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct TestFailure : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

class TestRegistry {
public:
    static TestRegistry& instance() {
        static TestRegistry reg;
        return reg;
    }

    void add(std::string name, std::function<void()> fn) {
        tests_.push_back({ std::move(name), std::move(fn) });
    }

    int run(const std::string& filter = "") const {
        int total = 0;
        int passed = 0;

        for (const auto& t : tests_) {
            if (!filter.empty() && t.name.find(filter) == std::string::npos) {
                continue;
            }

            ++total;
            std::cout << "[ RUN  ] " << t.name << "\n";
            try {
                t.fn();
                ++passed;
                std::cout << "[ PASS ] " << t.name << "\n";
            }
            catch (const TestFailure& e) {
                std::cout << "[ FAIL ] " << t.name << "\n    " << e.what() << "\n";
            }
            catch (const std::exception& e) {
                std::cout << "[ FAIL ] " << t.name << "\n    Unhandled: " << e.what() << "\n";
            }
        }

        std::cout << "\n========================================\n"
            << "Result: " << passed << " / " << total << " passed\n"
            << "========================================\n";
        return (passed == total) ? 0 : 1;
    }

private:
    std::vector<TestCase> tests_;
};

struct TestRegistrar {
    TestRegistrar(const char* name, void (*fn)()) {
        TestRegistry::instance().add(name, fn);
    }
};

#define TEST_CASE(name)                                                       \
    static void test_fn_##name();                                             \
    static TestRegistrar test_reg_##name(#name, &test_fn_##name);             \
    static void test_fn_##name()

#define CHECK(cond)                                                           \
    do {                                                                      \
        if (!(cond)) {                                                        \
            std::ostringstream oss_;                                          \
            oss_ << __FILE__ << ":" << __LINE__ << " CHECK(" #cond ") failed";\
            throw TestFailure(oss_.str());                                    \
        }                                                                     \
    } while (false)

#define CHECK_EQ(actual, expected)                                            \
    do {                                                                      \
        const auto a_ = (actual);                                             \
        const auto e_ = (expected);                                           \
        if (!(a_ == e_)) {                                                    \
            std::ostringstream oss_;                                          \
            oss_ << __FILE__ << ":" << __LINE__                               \
                 << " CHECK_EQ failed: actual=" << a_ << ", expected=" << e_; \
            throw TestFailure(oss_.str());                                    \
        }                                                                     \
    } while (false)

#define CHECK_NEAR(actual, expected, eps)                                     \
    do {                                                                      \
        const double a_ = static_cast<double>(actual);                        \
        const double e_ = static_cast<double>(expected);                      \
        const double tol_ = static_cast<double>(eps);                         \
        const double diff_ = std::abs(a_ - e_);                               \
        if (!(diff_ <= tol_)) {                                               \
            std::ostringstream oss_;                                          \
            oss_ << std::setprecision(12)                                     \
                 << __FILE__ << ":" << __LINE__                               \
                 << " CHECK_NEAR failed: actual=" << a_                       \
                 << ", expected=" << e_                                       \
                 << ", |diff|=" << diff_ << " > " << tol_;                    \
            throw TestFailure(oss_.str());                                    \
        }                                                                     \
    } while (false)