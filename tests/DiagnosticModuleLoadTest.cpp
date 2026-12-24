#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;

    const std::filesystem::path modulePath(argv[1]);
    const auto logPath = modulePath.parent_path() / L"Nioh1DynamicInputIconsDiagnostic.log";
    std::error_code error;
    const auto offset = std::filesystem::exists(logPath, error)
        ? std::filesystem::file_size(logPath, error) : 0;
    if (error) return 1;

    if (!LoadLibraryW(modulePath.c_str())) {
        std::cerr << "Diagnostic module did not load: " << GetLastError() << '\n';
        return 1;
    }

    const auto marker = "PID " + std::to_string(GetCurrentProcessId()) + " | ";
    for (int attempt = 0; attempt < 100; ++attempt) {
        std::ifstream log(logPath, std::ios::binary);
        if (log && log.seekg(static_cast<std::streamoff>(offset))) {
            const std::string appended{std::istreambuf_iterator<char>(log), {}};
            if (appended.find(marker + "Host identity: unsupported") != std::string::npos &&
                appended.find(marker + "Diagnostic finished") != std::string::npos) {
                if (appended.find("Fixture result:") != std::string::npos) {
                    std::cerr << "Unsupported host unexpectedly ran fixtures\n";
                    return 1;
                }
                std::cout << "Diagnostic loaded and refused the unsupported test host.\n";
                return 0;
            }
        }
        Sleep(100);
    }

    std::cerr << "Diagnostic did not report completion for the unsupported host\n";
    return 1;
}
