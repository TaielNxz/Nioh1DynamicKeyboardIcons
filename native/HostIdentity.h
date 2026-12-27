#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <filesystem>
#include <optional>

namespace nioh::icons::host {
std::optional<std::filesystem::path> modulePath(HMODULE module);
bool supportedHost();
// Keeps the module loaded until the process exits.
bool pinModule(HMODULE module) noexcept;
}
