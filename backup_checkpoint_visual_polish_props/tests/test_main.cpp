#include <iostream>

#include "TestFramework.h"

int main() {
    const std::vector<pawtest::TestCase>& cases = pawtest::registry();
    int passed = 0;
    int failed = 0;

    std::cout << "==============================================\n";
    std::cout << "Pega Toto! - Suite de Testes Headless (Fases 1, 2, 3, 3.1, 3.2, 3.3 e 3.4)\n";
    std::cout << "==============================================\n";

    for (std::size_t i = 0; i < cases.size(); ++i) {
        bool caseFailed = false;
        cases[i].fn(caseFailed);
        if (caseFailed) {
            ++failed;
            std::cout << "[FAIL] " << cases[i].name << "\n";
        } else {
            ++passed;
            std::cout << "[PASS] " << cases[i].name << "\n";
        }
    }

    std::cout << "----------------------------------------------\n";
    std::cout << "Total: " << (passed + failed)
              << " | Aprovados: " << passed
              << " | Reprovados: " << failed << "\n";
    std::cout << "==============================================\n";

    return (failed == 0) ? 0 : 1;
}
