#include "EditorDelivery.h"
#include "HostIdentity.h"
#include "editor/EditorPromptPresenter.h"

#include <MinHook.h>
#include <array>
#include <atomic>
#include <fstream>
#include <mutex>
#include <set>
#include <utility>

extern "C" void EditorDeliveryRelay();

namespace {
using namespace nioh::icons::editor;
using nioh::icons::EditorActionPromptRequest;
using nioh::icons::host::modulePath;
using nioh::icons::host::supportedHost;

using DeliverText = std::uint8_t (*)(void*, std::uint32_t, const char16_t*, std::int32_t);
std::atomic<DeliverText> original{};
std::uintptr_t image{};

template <typename T>
bool readGame(std::uintptr_t address, T& value) noexcept {
    SIZE_T bytesRead = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                             &value, sizeof(value), &bytesRead) && bytesRead == sizeof(value);
}

struct MenuRow {
    std::uint32_t row;
    std::uint32_t actionKey;
};

const std::u16string& keepForProcessLifetime(std::u16string text) {
    struct Store {
        std::mutex mutex;
        std::set<std::u16string> labels;
    };
    // The game can hold the pointer after the original function returns.
    static auto* const store = new Store;
    const std::lock_guard lock(store->mutex);
    return *store->labels.emplace(std::move(text)).first;
}

std::optional<std::u16string> resolveReplacement(std::uintptr_t menuRow, std::uint32_t control,
                                                  const char16_t* text, std::int32_t length) {
    constexpr std::u16string_view square = u"^00~SQUARE~";
    if (!text || length != static_cast<std::int32_t>(square.size() + 1)) return std::nullopt;

    MenuRow record{};
    std::array<char16_t, square.size() + 1> originalText{};
    std::uintptr_t settings{};
    EditorActionPromptRequest request{};
    if (!readGame(menuRow, record) || record.row != 0 ||
        !readGame(reinterpret_cast<std::uintptr_t>(text), originalText) ||
        originalText.back() != u'\0' ||
        !readGame(image + 0x1B456C0, request.profile) || request.profile > 1 ||
        !readGame(image + 0x189F420, settings) || !settings ||
        !readGame(settings + 0xC84, request.assignmentRecord)) {
        return std::nullopt;
    }
    request.actionKey = record.actionKey;
    request.control = control;
    request.originalPrompt = {originalText.data(), square.size()};
    return nioh::icons::presentEditorActionPrompt(request);
}

bool matchesImageCode() noexcept {
    // Verify the original function entry and its call from the icon column.
    constexpr std::array<std::uint8_t, 10> entry{0x48, 0x89, 0x5C, 0x24, 0x08,
                                              0x48, 0x89, 0x6C, 0x24, 0x10};
    constexpr std::array<std::uint8_t, 10> caller{0xBA, 0x0B, 0, 0, 0,
                                               0xE8, 0x77, 0xBD, 0x20, 0};
    std::array<std::uint8_t, 10> actualEntry{}, actualCaller{};
    return readGame(image + deliverTextRva, actualEntry) && actualEntry == entry &&
        readGame(image + symbolCallerRva - caller.size(), actualCaller) && actualCaller == caller;
}

bool install(HMODULE module, std::ostream& log) {
    image = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    if (!image || !matchesImageCode()) {
        log << "Editor delivery code did not match the supported build.\n";
        return false;
    }
    auto status = MH_Initialize();
    if (status != MH_OK) {
        log << "Hook initialization failed: " << MH_StatusToString(status) << '\n';
        return false;
    }
    auto* target = reinterpret_cast<void*>(image + deliverTextRva);
    void* trampoline = nullptr;
    status = MH_CreateHook(target, reinterpret_cast<void*>(&EditorDeliveryRelay), &trampoline);
    if (status != MH_OK) {
        log << "Hook creation failed: " << MH_StatusToString(status) << '\n';
        MH_Uninitialize();
        return false;
    }
    HMODULE pinned{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                           reinterpret_cast<LPCWSTR>(module), &pinned)) {
        log << "Could not retain the editor module for the lifetime of the game.\n";
        MH_RemoveHook(target);
        MH_Uninitialize();
        return false;
    }
    original.store(reinterpret_cast<DeliverText>(trampoline), std::memory_order_release);
    status = MH_EnableHook(target);
    if (status != MH_OK) {
        log << "Editor hook activation failed: " << MH_StatusToString(status) << '\n';
        MH_RemoveHook(target);
        MH_Uninitialize();
        return false;
    }
    return true;
}

DWORD WINAPI runEditorIntegration(void* module) noexcept {
    try {
        const auto path = modulePath(static_cast<HMODULE>(module));
        if (!path) return 1;
        std::ofstream log(path->parent_path() / L"EditorIntegration.log",
                          std::ios::binary | std::ios::app);
        if (!log) return 1;
        log << "PID " << GetCurrentProcessId() << " | Editor integration started.\n";
        if (!supportedHost()) {
            log << "Unsupported executable. Editor integration inactive.\n";
            return 0;
        }
        if (!install(static_cast<HMODULE>(module), log)) return 1;
        log << "Editor integration active for the Weak Attack symbol.\n";
        return 0;
    } catch (...) {
        return 1;
    }
}
}

extern "C" std::uint8_t DeliverEditorPrompt(void* panel, std::uint32_t control,
                                            const char16_t* text, std::int32_t length,
                                            std::uintptr_t caller, std::uintptr_t menuRow) noexcept {
    const auto deliver = original.load(std::memory_order_acquire);
    if (isWeakAttackDelivery(image, caller, menuRow, control)) {
        try {
            if (auto replacement = resolveReplacement(menuRow, control, text, length)) {
                const auto& retained = keepForProcessLifetime(std::move(*replacement));
                text = retained.c_str();
                length = static_cast<std::int32_t>(retained.size() + 1);
            }
        } catch (...) {
            // Keep the input arguments when replacement preparation fails.
        }
    }
    return deliver(panel, control, text, length);
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE worker = CreateThread(nullptr, 0, runEditorIntegration, module, 0, nullptr);
        if (!worker) return FALSE;
        CloseHandle(worker);
    }
    return TRUE;
}
