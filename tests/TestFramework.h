#pragma once
// Mini-cadre de tests sans dépendance, compilable avec MSVC et GCC.

#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace aztest {

struct TestCase { const char* name; std::function<void()> fn; };

inline std::vector<TestCase>& Registry() { static std::vector<TestCase> r; return r; }
inline int& Failures() { static int f = 0; return f; }

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { Registry().push_back({ name, std::move(fn) }); }
};

inline void Fail(const char* file, int line, const std::string& expr)
{
    ++Failures();
    std::cerr << file << "(" << line << "): échec : " << expr << "\n";
}

} // namespace aztest

#define AZ_CAT2(a, b) a##b
#define AZ_CAT(a, b) AZ_CAT2(a, b)
#define TEST(name)                                                              \
    static void name();                                                         \
    static aztest::Registrar AZ_CAT(reg_, name)(#name, name);                   \
    static void name()
#define CHECK(expr) do { if (!(expr)) aztest::Fail(__FILE__, __LINE__, #expr); } while (0)
#define CHECK_EQ(a, b) do { if (!((a) == (b))) aztest::Fail(__FILE__, __LINE__, #a " == " #b); } while (0)
