#pragma once

#include <iosfwd>

namespace nioh::icons {

// Runs known, owned fixtures and writes diagnostic results. The report does
// not classify these fixtures as live editor observations.
bool writeDiagnosticFixtures(std::ostream& output);

}
