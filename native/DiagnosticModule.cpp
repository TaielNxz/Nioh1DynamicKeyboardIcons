#include "DiagnosticReport.h"
#include "HostIdentity.h"

#include <fstream>
#include <string>

namespace {

using nioh::icons::host::modulePath;
using nioh::icons::host::pinModule;
using nioh::icons::host::supportedHost;

DWORD WINAPI runDiagnostic(void* module) noexcept {
    // Unloading the module would remove the code this worker is running.
    if (!pinModule(static_cast<HMODULE>(module))) return 1;
    try {
        const auto path = modulePath(static_cast<HMODULE>(module));
        if (!path) return 1;

        std::ofstream output(path->parent_path() / L"Nioh1DynamicInputIconsDiagnostic.log",
                             std::ios::binary | std::ios::app);
        if (!output) return 1;

        const auto prefix = "PID " + std::to_string(GetCurrentProcessId()) + " | ";
        output << prefix << "Diagnostic started\n";

        if (!supportedHost()) {
            output << prefix << "Host identity: unsupported\n";
            output << prefix << "Diagnostic finished\n";
            return 0;
        }

        output << prefix << "Host identity: Nioh 1.24.8.0 verified\n";
        const bool passed = nioh::icons::writeDiagnosticFixtures(output);
        output << prefix << "Diagnostic finished\n";
        return passed ? 0 : 1;
    } catch (...) {
        return 1;
    }
}

}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE worker = CreateThread(nullptr, 0, runDiagnostic, module, 0, nullptr);
        if (!worker) return FALSE;
        CloseHandle(worker);
    }
    return TRUE;
}
