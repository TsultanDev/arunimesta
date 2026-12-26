#pragma once

#include <cstddef>
#include <cstdio>
#include <functional>
#include <print>
#include <string_view>
#include <vector>

namespace aru::test {
    struct TestContext {
        size_t failureCount{0u};

        void recordFailure(std::string_view file, int line, std::string_view expression) {
            ++failureCount;
            std::println(stderr, "  FAIL [{}:{}] {}", file, line, expression);
        }
    };

    struct TestCase {
        std::string_view             name{};
        std::function<void(TestContext&)> fn{};
    };

    inline std::vector<TestCase>& registry() {
        static std::vector<TestCase> tests{};
        return tests;
    }

    struct TestRegistrar {
        TestRegistrar(std::string_view name, std::function<void(TestContext&)> fn) {
            registry().push_back(TestCase{
                .name = name,
                .fn   = std::move(fn)
            });
        }
    };

    inline int runAllTests() {
        size_t passedTests = 0u;
        size_t failedTests = 0u;

        for (const TestCase& test : registry()) {
            TestContext ctx{};
            test.fn(ctx);
            if (ctx.failureCount == 0u) {
                ++passedTests;
                std::println("[PASS] {}", test.name);
            }
            else {
                ++failedTests;
                std::println(stderr, "[FAIL] {} ({} assertion(s) failed)", test.name, ctx.failureCount);
            }
        }

        std::println("Summary: {} passed, {} failed, {} total", passedTests, failedTests, passedTests + failedTests);
        return (failedTests == 0u) ? 0 : 1;
    }
}

#define ARU_TEST_CONCAT_INNER(a, b) a##b
#define ARU_TEST_CONCAT(a, b) ARU_TEST_CONCAT_INNER(a, b)

#define ARU_TEST(name)                                                                                \
    static void ARU_TEST_CONCAT(aruTestFn_, __LINE__)(aru::test::TestContext& aruTestCtx);            \
    static const aru::test::TestRegistrar ARU_TEST_CONCAT(aruTestReg_, __LINE__)(                     \
        name,                                                                                         \
        ARU_TEST_CONCAT(aruTestFn_, __LINE__)                                                         \
    );                                                                                                \
    static void ARU_TEST_CONCAT(aruTestFn_, __LINE__)(aru::test::TestContext& aruTestCtx)

#define ARU_EXPECT(cond)                                                                              \
    do {                                                                                              \
        if (!(cond)) {                                                                                \
            aruTestCtx.recordFailure(__FILE__, __LINE__, #cond);                                      \
        }                                                                                             \
    } while (false)

#define ARU_EXPECT_EQ(actual, expected)                                                               \
    do {                                                                                              \
        if (!((actual) == (expected))) {                                                              \
            aruTestCtx.recordFailure(__FILE__, __LINE__, #actual " == " #expected);                   \
        }                                                                                             \
    } while (false)
