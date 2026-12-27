#include "HostIdentity.h"

#include <wincrypt.h>
#include <array>
#include <fstream>
#include <string>
#include <vector>

namespace nioh::icons::host {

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

bool pinModule(HMODULE module) noexcept {
    HMODULE pinned = nullptr;
    return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                              reinterpret_cast<LPCWSTR>(module), &pinned) != FALSE;
}

}
