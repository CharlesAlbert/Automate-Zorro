#include "TestFramework.h"

int main()
{
    int ran = 0;
    for (const auto& t : aztest::Registry()) {
        int before = aztest::Failures();
        std::cout << std::flush;
        std::cerr << "... " << t.name << std::endl; // nom visible même si le test plante
        t.fn();
        ++ran;
        std::cout << (aztest::Failures() == before ? "[ OK ] " : "[ÉCHEC] ") << t.name << std::endl;
    }
    std::cout << ran << " test(s), " << aztest::Failures() << " échec(s)\n";
    return aztest::Failures() == 0 ? 0 : 1;
}
