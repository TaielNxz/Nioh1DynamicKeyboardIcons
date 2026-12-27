#pragma once

#include <MinHook.h>

#include <atomic>
#include <ostream>

namespace nioh::icons::hooks {

struct InstallResult {
    const char* failure = nullptr; // Failed operation, or null when the hook is active.
    MH_STATUS status = MH_OK;
    MH_STATUS recovery = MH_OK; // Result of removing the hook after a failed activation.

    explicit operator bool() const noexcept { return failure == nullptr; }
};

inline std::ostream& operator<<(std::ostream& output, const InstallResult& result) {
    if (result) return output << "active";
    output << result.failure;
    if (result.status != MH_OK) output << " (" << MH_StatusToString(result.status) << ')';
    if (result.recovery != MH_OK) {
        output << ", hook removal failed (" << MH_StatusToString(result.recovery) << ')';
    }
    return output;
}

// Publishes the trampoline before the detour can run. MinHook reports a failed activation
// before it patches the target, so no call can be using the trampoline when it is removed.
// If the removal also fails, the trampoline stays allocated and published.
template <typename Function>
InstallResult install(void* target, void* detour, std::atomic<Function>& original) noexcept {
    void* trampoline = nullptr;
    const auto created = MH_CreateHook(target, detour, &trampoline);
    if (created != MH_OK) return {"hook creation failed", created};
    original.store(reinterpret_cast<Function>(trampoline), std::memory_order_release);

    const auto enabled = MH_EnableHook(target);
    if (enabled == MH_OK) return {};
    const auto removed = MH_RemoveHook(target);
    if (removed == MH_OK) original.store(nullptr, std::memory_order_release);
    return {"hook activation failed", enabled, removed};
}

}
