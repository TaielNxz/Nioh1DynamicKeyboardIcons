#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <filesystem>
#include <optional>

namespace nioh::icons::host {
std::optional<std::filesystem::path> modulePath(HMODULE module);
bool supportedHost();
}
