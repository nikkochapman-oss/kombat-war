// A very small test framework: TEST("what holds") { CHECK(...); }
#pragma once

#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace testing {

struct Test {
    std::string name;
    std::function<void()> run;
};
inline std::vector<Test>& allTests() {
    static std::vector<Test> tests;
    return tests;
}
/** What went wrong in the test that is running. */
inline std::vector<std::string>& failures() {
    static std::vector<std::string> found;
    return found;
}

struct Registration {
    Registration(std::string name, std::function<void()> run) { allTests().push_back({std::move(name), std::move(run)}); }
};

inline void check(bool isTrue, const char* what, const char* file, int line) {
    if (isTrue) return;
    std::ostringstream text;
    text << file << ':' << line << ": " << what;
    failures().push_back(text.str());
}

} // namespace testing

#define TESTING_JOIN_NOW(a, b) a##b
#define TESTING_JOIN(a, b) TESTING_JOIN_NOW(a, b)
#define TEST(name)                                                                                              \
    static void TESTING_JOIN(test, __LINE__)();                                                                 \
    static const testing::Registration TESTING_JOIN(registration, __LINE__)(name, TESTING_JOIN(test, __LINE__)); \
    static void TESTING_JOIN(test, __LINE__)()
#define CHECK(condition) testing::check(static_cast<bool>(condition), #condition, __FILE__, __LINE__)
