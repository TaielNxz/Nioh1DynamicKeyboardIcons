#include "EditorDelivery.h"
#include "EditorGraphics.h"
#include "HookInstall.h"
#include "HostIdentity.h"
#include "editor/EditorPromptPresenter.h"
#include "editor/InterfaceIcons.h"
#include "HudBindings.h"

#include <MinHook.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

extern "C" void EditorDeliveryRelay();

namespace {
using namespace nioh::icons::editor;
using nioh::icons::host::modulePath;
using nioh::icons::host::pinModule;
using nioh::icons::host::supportedHost;

using DeliverText = std::uint8_t (*)(void*, std::uint32_t, const char16_t*, std::int32_t);
using SetPaneText = void (*)(void*, const char16_t*, std::int32_t);
std::atomic<DeliverText> original{};
std::atomic<SetPaneText> originalSetPaneText{};
std::atomic<bool> gestureCaptionActive{};
std::uintptr_t image{};
nioh::icons::EditorPromptHistory history;
std::filesystem::path historyFile;
std::filesystem::path integrationLogFile;
std::mutex historyMutex;
std::mutex cachedHudMutex;
std::optional<nioh::icons::HudTiles> cachedHudTiles;

void logHudEvent(const nioh::icons::hud::Event& ev) noexcept {
    try {
        if (integrationLogFile.empty()) return;
        std::ofstream log(integrationLogFile, std::ios::binary | std::ios::app);
        if (!log) return;
        switch (ev.kind) {
        case nioh::icons::hud::EventKind::FirstCall:
            log << "Dynamic HUD bridge: first PSSetShaderResources (slot=" << ev.slotIndex
                << ", start=" << ev.start << ", count=" << ev.count << ")\n";
            break;
        case nioh::icons::hud::EventKind::FirstT70:
            log << "Dynamic HUD bridge: first t70 (slot=" << ev.slotIndex
                << ", start=" << ev.start << ", count=" << ev.count
                << ", tex=" << ev.width << "x" << ev.height
                << ", replaced=" << (ev.replaced ? "yes" : "no") << ")\n";
            break;
        case nioh::icons::hud::EventKind::FirstReplaced:
            log << "Dynamic HUD bridge: t70 active (slot=" << ev.slotIndex << ")\n";
            break;
        }
    } catch (...) {
    }
}

bool readGameBytes(std::uintptr_t address, void* value, SIZE_T size) noexcept {
    SIZE_T bytesRead = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                             value, size, &bytesRead) && bytesRead == size;
}

template <typename T>
bool readGame(std::uintptr_t address, T& value) noexcept {
    return readGameBytes(address, &value, sizeof(value));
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

std::optional<std::u16string> resolveReplacement(const EditorDelivery& delivery,
                                                std::uintptr_t menuRow, std::uint32_t control,
                                                const char16_t* text, std::int32_t length) {
    std::array<char16_t, 96> originalText{};
    if (!text || length < 2 || length > static_cast<std::int32_t>(originalText.size())) {
        return std::nullopt;
    }
    const auto size = static_cast<std::size_t>(length);
    const std::u16string_view prompt(originalText.data(), size - 1);
    MenuRow record{};
    std::array<std::uint32_t, 6> assignment{};
    std::uint32_t profile{};
    std::uintptr_t settings{};
    if (!readGame(menuRow, record) || record.row != delivery.row || !record.actionKey ||
        !readGameBytes(reinterpret_cast<std::uintptr_t>(text), originalText.data(), size * sizeof(char16_t)) ||
        originalText[size - 1] != u'\0' || prompt.find(u'\0') != std::u16string_view::npos ||
        !readGame(image + 0x1B456C0, profile) || profile > 1 ||
        !readGame(image + 0x189F420, settings) || !settings ||
        !readGame(settings + delivery.assignmentOffset, assignment)) {
        return std::nullopt;
    }
    const std::lock_guard lock(historyMutex);
    auto replacement = history.presentRow(
        {{nioh::icons::Screen::AssignmentEditor, delivery.group, delivery.row, profile},
         control, prompt, nioh::icons::decodeEditorAssignment(assignment)},
        [&](std::uint32_t row) -> std::optional<nioh::icons::AssignmentFields> {
            const auto base = settings + delivery.assignmentOffset - delivery.row * sizeof(assignment);
            std::array<std::uint32_t, 6> sibling{};
            if (!readGame(base + row * sizeof(sibling), sibling)) return std::nullopt;
            return nioh::icons::decodeEditorAssignment(sibling);
        });
    if (!historyFile.empty() && !history.save(historyFile)) {
        std::ofstream log(historyFile.parent_path() / L"EditorIntegration.log", std::ios::app);
        log << "Cannot save icon history. Using session preferences only.\n";
        historyFile.clear();
    }
    return replacement;
}

#ifdef NIOH_TRACE_INTERFACE_SYMBOLS
// Only record symbol names, never translated text or user input.
// Uses its own mutex so disk flushes never contend with historyMutex/currentHud().
std::mutex interfaceLogMutex;
std::ofstream interfaceLog;
void traceSymbol(std::u16string_view name, unsigned code, unsigned profile,
                 const nioh::icons::InterfaceTiles& resolved) {
    const std::lock_guard lock(interfaceLogMutex);
    static std::map<std::pair<unsigned, std::u16string>, ULONGLONG> last;
    static unsigned count{};
    if (!interfaceLog.is_open() || count >= 512) return;
    if (name.find_first_not_of(u"ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") != name.npos) return;
    const auto now = GetTickCount64();
    auto& previous = last[{code, std::u16string(name)}];
    if (previous && now - previous < 5000) return;
    previous = now;
    ++count;
    interfaceLog << now << " code=" << code << " profile=" << profile << " symbol=";
    for (const auto c : name) interfaceLog.put(static_cast<char>(c));
    interfaceLog << " tile=";
    if (resolved.count == 0) {
        interfaceLog << -1;
    } else {
        for (unsigned i = 0; i < resolved.count; ++i) {
            if (i) interfaceLog << ',';
            interfaceLog << resolved.tiles[i];
        }
    }
    interfaceLog << std::endl;
}
#endif

bool isMenuVisible(std::uintptr_t manager, std::uintptr_t slotOffset) noexcept {
    std::uintptr_t menu{};
    std::uint8_t visible{};
    return manager && readGame(manager + slotOffset, menu) && menu &&
           readGame(menu + 0x28, visible) && visible != 0;
}

bool isControllerReferenceMenuVisible() noexcept {
    std::uintptr_t manager{};
    if (!readGame(image + 0x189F400, manager) || !manager) return false;
    // Menu::ControllerSettingList (0x130 -> +0x980, "Tabla de controles"),
    // Menu::ControllerSetting (0x3C -> +0x1E0), Menu::SteamControllerSetting (0x3D -> +0x1E8),
    // excluded when Menu::SteamKeymouseSetting (0x3E -> +0x1F0) is active.
    if (isMenuVisible(manager, 0x980)) return true;
    return (isMenuVisible(manager, 0x1E0) || isMenuVisible(manager, 0x1E8)) &&
           !isMenuVisible(manager, 0x1F0);
}

bool isDialogueMenuActive(std::uintptr_t manager, std::uintptr_t slotOffset) noexcept {
    std::uintptr_t menu{};
    std::uint8_t visible{};
    std::uint32_t state{};
    if (!manager || !readGame(manager + slotOffset, menu) || !menu) return false;
    return (readGame(menu + 0x28, visible) && visible != 0) ||
           (readGame(menu + 0x60, state) && state != 0);
}

nioh::icons::HudVisibility readHudVisibility() noexcept {
    nioh::icons::HudVisibility visibility{};
    std::uintptr_t manager{};
    if (!readGame(image + 0x189F400, manager) || !manager) return visibility;
    visibility.controllerDiagram = isControllerReferenceMenuVisible();
    // Menu::KajiTop (0x98 -> +0x4C0, Blacksmith) and Menu::TeaTop (0xDA -> +0x6D0, Hidden Teahouse).
    visibility.talkBalloon = isMenuVisible(manager, 0x4C0) || isMenuVisible(manager, 0x6D0);
    // Menu::KajiTalkTop (0x9F -> +0x4F8) and Menu::TeaTalkTop (0xE2 -> +0x710).
    visibility.npcDialogue = !visibility.controllerDiagram &&
                             (isDialogueMenuActive(manager, 0x4F8) ||
                              isDialogueMenuActive(manager, 0x710));
    return visibility;
}

auto readBindings(std::uintptr_t settings) {
    return [settings](unsigned group, unsigned row) -> std::optional<nioh::icons::AssignmentFields> {
        constexpr unsigned offsets[]{0xC84,0xF84,0x11C4,0x14C4,0x1944};
        constexpr unsigned sizes[]{22,14,19,33,32};
        if (group >= 5 || row >= sizes[group]) return std::nullopt;
        std::array<std::uint32_t, 6> record{};
        if (!readGame(settings + offsets[group] + row * sizeof(record), record))
            return std::nullopt;
        return nioh::icons::decodeEditorAssignment(record);
    };
}

std::optional<nioh::icons::HudTiles> currentHud() {
    std::unique_lock lock(historyMutex, std::try_to_lock);
    if (!lock) {
        const std::lock_guard cacheLock(cachedHudMutex);
        return cachedHudTiles;
    }
    std::uintptr_t settings{};
    std::uint32_t profile{};
    if (!readGame(image + 0x189F420, settings) || !settings ||
        !readGame(settings + 0xC44, profile) || profile > 1) return nioh::icons::HudTiles{};
    const auto visibility = readHudVisibility();
    const auto tiles = nioh::icons::hudTiles(history, profile, readBindings(settings), visibility);
    lock.unlock();
    {
        const std::lock_guard cacheLock(cachedHudMutex);
        cachedHudTiles = tiles;
    }
    return tiles;
}

nioh::icons::InterfaceTiles resolveInterface(std::u16string_view name, unsigned code) noexcept {
    try {
        // Keep gamepad-only Controls screens (diagram and "Tabla de controles")
        // on native controller icons while keeping code-0 navigation footers dynamic.
        if (code == 8 && isControllerReferenceMenuVisible()) return {};
        std::uintptr_t settings{};
        std::uint32_t profile{};
        if (!readGame(image + 0x189F420, settings) || !settings ||
            !readGame(settings + 0xC44, profile) || profile > 1) return {};
        nioh::icons::InterfaceTiles resolved{};
        {
            const std::lock_guard lock(historyMutex);
            resolved = nioh::icons::interfaceTiles(history, name, profile, readBindings(settings), code);
        }
#ifdef NIOH_TRACE_INTERFACE_SYMBOLS
        traceSymbol(name, code, profile, resolved);
#endif
        return resolved;
    } catch (...) {
        return {};
    }
}

struct RewrittenDeliveryText {
    std::u16string text;
    std::int32_t length{};
};

std::optional<RewrittenDeliveryText> resolveCompoundPromptReplacement(
    const char16_t* text, std::int32_t length) {
    if (!text) return std::nullopt;
    constexpr std::size_t maxUnits = 2048;
    std::array<char16_t, maxUnits> buffer{};
    std::size_t copyUnits = 0;
    bool hadExplicitNull = false;
    if (length > 0) {
        if (static_cast<std::size_t>(length) > maxUnits) return std::nullopt;
        copyUnits = static_cast<std::size_t>(length);
        if (!readGameBytes(reinterpret_cast<std::uintptr_t>(text), buffer.data(),
                           copyUnits * sizeof(char16_t))) {
            return std::nullopt;
        }
        std::size_t actualLen = 0;
        while (actualLen < copyUnits && buffer[actualLen] != u'\0') ++actualLen;
        hadExplicitNull = actualLen < copyUnits;
        copyUnits = actualLen;
    } else {
        // Null-terminated delivery (CTextBoxPane::CopyText scans until NUL when length <= 0).
        // Read in small chunks so we never cross into an unmapped page past NUL.
        constexpr std::size_t chunkUnits = 32;
        bool foundNull = false;
        while (copyUnits < maxUnits && !foundNull) {
            const std::size_t step = (maxUnits - copyUnits < chunkUnits) ? (maxUnits - copyUnits) : chunkUnits;
            std::size_t readable = step;
            while (readable > 0 &&
                   !readGameBytes(reinterpret_cast<std::uintptr_t>(text + copyUnits),
                                  buffer.data() + copyUnits, readable * sizeof(char16_t))) {
                readable /= 2;
            }
            if (readable == 0) return std::nullopt;
            for (std::size_t i = 0; i < readable; ++i) {
                if (buffer[copyUnits + i] == u'\0') {
                    copyUnits += i;
                    foundNull = true;
                    break;
                }
            }
            if (!foundNull) copyUnits += readable;
        }
        if (!foundNull) return std::nullopt;
    }
    const std::u16string_view view(buffer.data(), copyUnits);
    auto rewritten = rewriteCompoundPrompts(view);
    if (!rewritten) return std::nullopt;
    const std::int32_t newLength =
        length <= 0 ? 0 : static_cast<std::int32_t>(rewritten->size() + (hadExplicitNull ? 1 : 0));
    return RewrittenDeliveryText{std::move(*rewritten), newLength};
}

// Intercepts ktgl::scl::CTextBoxPane::SetText (0x53D5C0, vtable +0xD8), the
// single text sink reached by DeliverTextById (0xDDAEE0), DeliverTextLiteral
// (0xDDAF90), DeliverByPaneName (0xDDB140), and direct virtual calls.
// CTextBoxPane::SetText copies the UTF-16 buffer immediately via 0x53B070, so
// the rewritten temporary does not need process-lifetime retention.
void setPaneTextHook(void* pane, const char16_t* text, std::int32_t length) noexcept {
    const auto setText = originalSetPaneText.load(std::memory_order_acquire);
    std::optional<RewrittenDeliveryText> replacement;
    if (text && !isControllerReferenceMenuVisible()) {
        try {
            replacement = resolveCompoundPromptReplacement(text, length);
        } catch (...) {
            // Keep the original text when replacement preparation fails.
        }
    }
    // Call the game outside the handler so a failure can never deliver the text twice.
    if (replacement) {
        setText(pane, replacement->text.c_str(), replacement->length);
    } else {
        setText(pane, text, length);
    }
}

bool matchesTextBoxSetTextCode() noexcept {
    constexpr std::array<std::uint8_t, 16> entry{
        0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
        0xD9, 0x48, 0x3B, 0x91, 0x50, 0x01, 0x00, 0x00};
    std::array<std::uint8_t, 16> actual{};
    return readGame(image + textBoxSetTextRva, actual) && actual == entry;
}

nioh::icons::hooks::InstallResult installTextBoxSetTextHook() noexcept {
    if (!image || !matchesTextBoxSetTextCode()) {
        return {"the text box code did not match the supported build"};
    }
    auto* target = reinterpret_cast<void*>(image + textBoxSetTextRva);
    return nioh::icons::hooks::install(target, reinterpret_cast<void*>(&setPaneTextHook),
                                       originalSetPaneText);
}

std::optional<std::u16string> resolveGestureCaptionReplacement(const char16_t* text,
                                                               std::int32_t length) {
    std::array<char16_t, 256> originalText{};
    if (!text || length < 2 || length > static_cast<std::int32_t>(originalText.size())) {
        return std::nullopt;
    }
    const auto size = static_cast<std::size_t>(length);
    const std::u16string_view caption(originalText.data(), size - 1);
    std::uintptr_t manager{}, gesture{}, settings{};
    std::uint32_t g160{}, g154{}, profile{};
    if (!readGameBytes(reinterpret_cast<std::uintptr_t>(text), originalText.data(),
                       size * sizeof(char16_t)) ||
        originalText[size - 1] != u'\0' || caption.find(u'\0') != std::u16string_view::npos ||
        !readGame(image + 0x189F400, manager) || !manager ||
        !readGame(manager + 0x120, gesture) || !gesture ||
        !readGame(gesture + 0x160, g160) || !readGame(gesture + 0x154, g154) ||
        !readGame(image + 0x189F420, settings) || !settings ||
        !readGame(settings + 0xC44, profile) || profile > 1) {
        return std::nullopt;
    }
    const auto action = resolveGesturePromptAction(g160, g154);
    if (!action) return std::nullopt;

    const auto reader = readBindings(settings);
    const auto fields = reader(action->group, action->row);
    if (!fields) return std::nullopt;

    std::optional<std::u16string> formatted;
    {
        const std::lock_guard lock(historyMutex);
        auto snapshot = history;
        formatted = snapshot.presentRow(
            {{nioh::icons::Screen::AssignmentEditor, action->group, action->row, profile},
             11, u"^00~ACTION~", *fields},
            [&](std::uint32_t sibling) { return reader(action->group, sibling); });
    }
    if (!formatted) return std::nullopt;
    return rewriteGestureCaption(caption, action->token, *formatted);
}

bool matchesGestureCallerCode() noexcept {
    constexpr std::array<std::uint8_t, 10> caller{0xBA, 0x3E, 0, 0, 0,
                                                  0xE8, 0x3B, 0xE8, 0x17, 0};
    std::array<std::uint8_t, 10> actual{};
    return readGame(image + gestureCaptionCallerRva - caller.size(), actual) && actual == caller;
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

bool install(std::ostream& log) {
    image = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    if (!image || !matchesImageCode()) {
        log << "Editor delivery code did not match the supported build.\n";
        return false;
    }
    const auto status = MH_Initialize();
    if (status != MH_OK) {
        log << "Hook initialization failed: " << MH_StatusToString(status) << '\n';
        return false;
    }
    auto* target = reinterpret_cast<void*>(image + deliverTextRva);
    const auto hook = nioh::icons::hooks::install(
        target, reinterpret_cast<void*>(&EditorDeliveryRelay), original);
    if (hook) return true;
    log << "Editor integration inactive: " << hook << ".\n";
    // Keep MinHook's allocations if the hook could not be removed.
    if (hook.recovery == MH_OK) {
        const auto released = MH_Uninitialize();
        if (released != MH_OK) {
            log << "Hook library release failed: " << MH_StatusToString(released) << ".\n";
        }
    }
    return false;
}

void logUnexpectedStop() noexcept {
    try {
        if (integrationLogFile.empty()) return;
        std::ofstream log(integrationLogFile, std::ios::binary | std::ios::app);
        log << "Startup stopped by an unexpected error. Features already reported as active remain active.\n";
    } catch (...) {
    }
}

DWORD WINAPI runEditorIntegration(void* module) noexcept {
    // Hooks and this worker run code from the module, so it must never be unloaded.
    const bool pinned = pinModule(static_cast<HMODULE>(module));
    try {
        const auto path = modulePath(static_cast<HMODULE>(module));
        if (!path) return 1;
        integrationLogFile = path->parent_path() / L"EditorIntegration.log";
        std::ofstream log(integrationLogFile, std::ios::binary | std::ios::app);
        if (!log) return 1;
        log << "PID " << GetCurrentProcessId() << " | Editor integration started.\n";
        if (!pinned) {
            log << "Could not retain the editor module. Editor integration inactive.\n";
            return 1;
        }
        if (!supportedHost()) {
            log << "Unsupported executable. Editor integration inactive.\n";
            return 0;
        }
        historyFile = path->parent_path() / L"EditorIconHistory.txt";
        bool atlasActive = false;
        {
            const std::lock_guard lock(historyMutex);
            if (!install(log)) return 1;
            const auto atlas = nioh::icons::graphics::install(image, resolveInterface);
            if (atlas) {
                history.enableIcons();
                atlasActive = true;
                gestureCaptionActive.store(matchesGestureCallerCode(), std::memory_order_release);
                const auto compoundPrompts = installTextBoxSetTextHook();
#ifdef NIOH_TRACE_INTERFACE_SYMBOLS
                {
                    const std::lock_guard traceLock(interfaceLogMutex);
                    interfaceLog.open(path->parent_path() / L"InterfaceSymbols.log");
                }
#endif
                log << "Editor atlas handler active (155 tiles, gesture captions="
                    << (gestureCaptionActive.load(std::memory_order_acquire) ? "on" : "off")
                    << ", compound prompts=" << (compoundPrompts ? "on" : "off") << ").\n";
                if (!compoundPrompts) log << "Compound prompts: " << compoundPrompts << ".\n";
            } else {
                log << "Editor atlas unavailable: " << atlas << ". Using text labels.\n";
            }
            history.load(historyFile);
        }
        if (atlasActive) {
            log.flush();
            const auto hudStatus = nioh::icons::hud::install(
                currentHud, D3D_DRIVER_TYPE_HARDWARE, logHudEvent);
            log << "Dynamic HUD bridge: "
                << (hudStatus ? "ready" : "unavailable")
                << " (hooks=" << hudStatus.hookedCount
                << ", immediate=" << (hudStatus.immediate ? "on" : "off")
                << ", mt=" << (hudStatus.multithreaded ? "on" : "off")
                << ", deferred=" << (hudStatus.deferred ? "on" : "off") << ")\n";
            if (hudStatus.failure) log << "Dynamic HUD bridge: " << hudStatus.failure << ".\n";
            if (!hudStatus.firstHookFailure) {
                log << "Dynamic HUD bridge: first hook failure: " << hudStatus.firstHookFailure << ".\n";
            }
        }
        log << "Editor integration active for the five action groups.\n";
        return 0;
    } catch (...) {
        logUnexpectedStop();
        return 1;
    }
}
}

extern "C" std::uint8_t DeliverEditorPrompt(void* panel, std::uint32_t control,
                                            const char16_t* text, std::int32_t length,
                                            std::uintptr_t caller, std::uintptr_t menuRow) noexcept {
    const auto deliver = original.load(std::memory_order_acquire);
    if (const auto delivery = resolveEditorDelivery(image, caller, menuRow, control)) {
        try {
            if (auto replacement = resolveReplacement(*delivery, menuRow, control, text, length)) {
                const auto& retained = keepForProcessLifetime(std::move(*replacement));
                text = retained.c_str();
                length = static_cast<std::int32_t>(retained.size() + 1);
            }
        } catch (...) {
            // Keep the input arguments when replacement preparation fails.
        }
    } else if (gestureCaptionActive.load(std::memory_order_acquire) &&
               caller == image + gestureCaptionCallerRva && control == gestureCaptionControl) {
        try {
            if (auto replacement = resolveGestureCaptionReplacement(text, length)) {
                const auto& retained = keepForProcessLifetime(std::move(*replacement));
                text = retained.c_str();
                length = static_cast<std::int32_t>(retained.size() + 1);
            }
        } catch (...) {
            // Keep the original gesture caption on error.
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
