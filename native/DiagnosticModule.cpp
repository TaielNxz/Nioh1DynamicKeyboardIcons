#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>

#include "DiagnosticReport.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace {

constexpr DWORD supportedImageSize = 26943456;
constexpr std::array<BYTE, 32> supportedImageDigest{
    0x0C, 0x35, 0x08, 0xC6, 0xB4, 0xD0, 0x69, 0x6D,
    0x84, 0x42, 0x39, 0x49, 0xDF, 0x9F, 0xAC, 0xCB,
    0x3F, 0x9C, 0x6D, 0x93, 0x83, 0x38, 0x54, 0xE1,
    0xE1, 0x7A, 0x78, 0xD6, 0x6D, 0xEF, 0xC3, 0x89
};

std::optional<std::filesystem::path> modulePath(HMODULE module) {
    std::wstring path(32768, L'\0');
    const DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (!length || length >= path.size()) return std::nullopt;
    path.resize(length);
    return std::filesystem::path(path);
}

bool supportedHost() {
    const auto host = modulePath(nullptr);
    if (!host || CompareStringOrdinal(host->filename().c_str(), -1,
                                      L"nioh.exe", -1, TRUE) != CSTR_EQUAL) {
        return false;
    }

    std::error_code error;
    if (std::filesystem::file_size(*host, error) != supportedImageSize || error) return false;

    std::ifstream executable(*host, std::ios::binary);
    std::vector<BYTE> bytes(supportedImageSize);
    if (!executable.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())) ||
        executable.peek() != std::char_traits<char>::eof()) {
        return false;
    }

    std::array<BYTE, 32> digest{};
    DWORD digestSize = static_cast<DWORD>(digest.size());
    return CryptHashCertificate2(L"SHA256", 0, nullptr, bytes.data(), supportedImageSize,
                                 digest.data(), &digestSize) &&
           digestSize == digest.size() && digest == supportedImageDigest;
}

DWORD WINAPI runDiagnostic(void* module) noexcept {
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
