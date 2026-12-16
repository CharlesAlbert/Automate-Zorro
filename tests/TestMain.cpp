#include "TestFramework.h"

int main()
{
    int ran = 0;
    for (const auto& t : aztest::Registry()) {
        int before = aztest::Failures();
        t.fn();
        ++ran;
        std::cout << (aztest::Failures() == before ? "[ OK ] " : "[ÉCHEC] ") << t.name << "\n";
    }
    std::cout << ran << " test(s), " << aztest::Failures() << " échec(s)\n";
    return aztest::Failures() == 0 ? 0 : 1;
}
