#include "DiagnosticReport.h"

#include <iostream>
#include <sstream>
#include <string>

int main() {
    std::ostringstream output;
    if (!nioh::icons::writeDiagnosticFixtures(output)) {
        std::cerr << "Diagnostic fixture verification failed\n";
        return 1;
    }

    const auto report = output.str();
    const char* expected[] = {
        "Fixture data only; live editor state is not observed.",
        "captured keyboard profile: J [PASS]",
        "captured keyboard/mouse profile: LMB [PASS]",
        "reassigned attack: Space [PASS]",
        "another SQUARE action: original [PASS]",
        "Fixture result: PASS"
    };
    for (const auto* line : expected) {
        if (report.find(line) == std::string::npos) {
            std::cerr << "Missing diagnostic report line: " << line << '\n';
            return 1;
        }
    }
    std::cout << report;
    return 0;
}
