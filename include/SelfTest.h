#pragma once

#include <ostream>
#include <string>

// Automated end-to-end check. Software checks always run. With live=true it
// also drives the Corsair Commander Core XT (red, green, blue, white), checks
// fan RPM / fixed 100% / probe readouts, and confirms the device goes back to
// hardware mode. Prints a PASS/FAIL report to `out`, also saved to
// reportPath when it is not empty. Returns 0 when nothing failed.
int RunSelfTest(bool live, std::ostream& out, const std::string& reportPath = "");
