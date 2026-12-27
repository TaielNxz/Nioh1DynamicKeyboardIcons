#pragma once

#include "HookInstall.h"
#include "HostIdentity.h"
#include "editor/InterfaceIcons.h"
#include <MinHook.h>
#include <d3d11.h>
#include <tlhelp32.h>
#include <wrl/client.h>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

namespace nioh::icons::hud {
using Microsoft::WRL::ComPtr;
using View = ID3D11ShaderResourceView;
using Context = ID3D11DeviceContext;
using Bind = void (STDMETHODCALLTYPE*)(Context*, UINT, UINT, View* const*);
using Read = std::optional<HudTiles> (*)();

enum class EventKind { FirstCall, FirstT70, FirstReplaced };
struct Event {
    EventKind kind{};
    std::size_t slotIndex{};
    UINT start{};
    UINT count{};
    UINT width{};
    UINT height{};
    bool replaced{};
};
using OnEvent = void (*)(const Event&) noexcept;

struct InstallStatus {
    std::size_t hookedCount = 0;
    bool immediate = false;
    bool multithreaded = false;
    bool deferred = false;
    const char* failure = nullptr; // Set when no hook could be attempted.
    hooks::InstallResult firstHookFailure{};
    explicit operator bool() const noexcept { return hookedCount > 0; }
};

inline constexpr std::size_t maxSlots = 8;
inline std::array<std::atomic<Bind>, maxSlots> originals{};
inline std::array<void*, maxSlots> hookedTargets{};
inline std::size_t activeSlots = 0;
inline std::atomic<bool> seenFirstCall{};
inline std::atomic<bool> seenFirstT70{};
inline std::atomic<bool> seenFirstReplaced{};
inline Read reader{};
inline OnEvent onEvent{};

// 3DMigoto binds a second reference to our atlas at t70 for the UI
// shaders only. Replace that reference, leaving the actual atlas untouched.
// Shared across threads so deferred/worker contexts reuse the immutable Nx1
// SRV immediately without per-thread misses or flicker.
struct Table {
    std::mutex mutex;
    ComPtr<View> marker, view;
    HudTiles tiles{};
    ULONGLONG next{};

    void reset() noexcept {
        const std::lock_guard lock(mutex);
        marker.Reset();
        view.Reset();
        tiles = {};
        next = 0;
    }

    // The result owns a reference. Another thread can replace the cached view
    // before the caller finishes binding this one.
    ComPtr<View> resolve(View* source, UINT* outWidth = nullptr, UINT* outHeight = nullptr) {
        const std::lock_guard lock(mutex);
        if (marker.Get() != source) {
            ComPtr<ID3D11Resource> resource;
            ComPtr<ID3D11Texture2D> texture;
            source->GetResource(&resource);
            if (!resource || FAILED(resource.As(&texture))) return source;
            D3D11_TEXTURE2D_DESC desc{};
            texture->GetDesc(&desc);
            if (outWidth) *outWidth = desc.Width;
            if (outHeight) *outHeight = desc.Height;
            if (desc.Width != 768 || desc.Height != 480) return source;
            marker = source;
            view.Reset();
            next = 0;
        } else {
            if (outWidth) *outWidth = 768;
            if (outHeight) *outHeight = 480;
        }
        const auto now = GetTickCount64();
        if (now >= next) {
            const auto values = reader ? reader() : std::nullopt;
            if (values) {
                next = now + 50;
                if (!view || tiles != *values) {
                    ComPtr<ID3D11Device> device;
                    source->GetDevice(&device);
                    D3D11_TEXTURE2D_DESC desc{};
                    desc.Width = static_cast<UINT>(values->size());
                    desc.Height = desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
                    desc.Format = DXGI_FORMAT_R8_UNORM;
                    desc.Usage = D3D11_USAGE_IMMUTABLE;
                    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                    D3D11_SUBRESOURCE_DATA data{values->data(), desc.Width, 0};
                    ComPtr<ID3D11Texture2D> texture;
                    ComPtr<View> nextView;
                    if (SUCCEEDED(device->CreateTexture2D(&desc, &data, &texture)) &&
                        SUCCEEDED(device->CreateShaderResourceView(texture.Get(), nullptr, &nextView))) {
                        view = std::move(nextView);
                        tiles = *values;
                    }
                }
            }
        }
        return view ? view : ComPtr<View>(source);
    }
};

inline Table& sharedTable() {
    static auto* const instance = new Table;
    return *instance;
}

inline void dispatchBind(std::size_t slotIndex, Context* context, UINT start, UINT count,
                         View* const* views) noexcept {
    const auto forward = originals[slotIndex].load(std::memory_order_acquire);
    if (!forward) return;

    thread_local bool inBind = false;
    if (inBind) {
        forward(context, start, count, views);
        return;
    }
    struct Guard {
        bool& flag;
        ~Guard() { flag = false; }
    } guard{inBind};
    inBind = true;

    if (!seenFirstCall.exchange(true, std::memory_order_relaxed) && onEvent) {
        onEvent({EventKind::FirstCall, slotIndex, start, count, 0, 0, false});
    }

    if (views && count > 0 && count <= D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT &&
        start <= 70 && 70 - start < count && views[70 - start]) {
        try {
            auto* const source = views[70 - start];
            UINT width = 0, height = 0;
            const auto resolved = sharedTable().resolve(source, &width, &height);
            View* const replacement = resolved.Get();
            const bool replaced = replacement != source;
            if (!seenFirstT70.exchange(true, std::memory_order_relaxed) && onEvent) {
                onEvent({EventKind::FirstT70, slotIndex, start, count, width, height, replaced});
            }
            if (replaced) {
                if (!seenFirstReplaced.exchange(true, std::memory_order_relaxed) && onEvent) {
                    onEvent({EventKind::FirstReplaced, slotIndex, start, count, width, height, true});
                }
                if (count == 1) {
                    forward(context, start, count, &replacement);
                } else {
                    std::array<View*, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT> patched{};
                    std::memcpy(patched.data(), views, count * sizeof(View*));
                    patched[70 - start] = replacement;
                    forward(context, start, count, patched.data());
                }
                return;
            }
        } catch (...) {
            // Unmodified marker dimensions tell the shader to fall back.
        }
    }
    forward(context, start, count, views);
}

template <std::size_t I>
inline void STDMETHODCALLTYPE bindSlot(Context* context, UINT start, UINT count,
                                       View* const* views) noexcept {
    dispatchBind(I, context, start, count, views);
}

inline constexpr std::array<Bind, maxSlots> detours{
    &bindSlot<0>, &bindSlot<1>, &bindSlot<2>, &bindSlot<3>,
    &bindSlot<4>, &bindSlot<5>, &bindSlot<6>, &bindSlot<7>,
};

inline std::optional<std::wstring> systemD3d11Path() {
    wchar_t dir[MAX_PATH]{};
    const auto n = GetSystemDirectoryW(dir, MAX_PATH);
    if (!n || n >= MAX_PATH) return std::nullopt;
    std::wstring path(dir, n);
    if (!path.empty() && path.back() != L'\\') path += L'\\';
    path += L"d3d11.dll";
    return path;
}

inline bool matchesPath(HMODULE module, const std::wstring& expected) {
    if (!module) return false;
    const auto actual = host::modulePath(module);
    return actual &&
           CompareStringOrdinal(actual->c_str(), -1, expected.c_str(), -1, TRUE) == CSTR_EQUAL;
}

inline HMODULE findLoadedModule(const std::wstring& expected) noexcept {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return nullptr;
    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    HMODULE found = nullptr;
    if (Module32FirstW(snapshot, &entry)) {
        do {
            if (CompareStringOrdinal(entry.szExePath, -1, expected.c_str(), -1, TRUE) == CSTR_EQUAL) {
                found = entry.hModule;
                break;
            }
        } while (Module32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found;
}

// Obtain the real System32\d3d11.dll handle, bypassing 3DMigoto's load_library_redirect=2
// so we hook the underlying D3D11 contexts instead of 3DMigoto's HackerContext wrapper.
// The returned reference is kept for the process lifetime because the hooks patch this module.
inline HMODULE loadSystemD3d11() {
    const auto expected = systemD3d11Path();
    if (!expected) return nullptr;

    if (const auto loaded = findLoadedModule(*expected)) {
        HMODULE pinned = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                               reinterpret_cast<LPCWSTR>(loaded), &pinned) &&
            matchesPath(pinned, *expected)) {
            return pinned;
        }
    }

    if (const auto loaded = LoadLibraryW(expected->c_str())) {
        if (matchesPath(loaded, *expected)) return loaded;
        FreeLibrary(loaded);
    }

    if (const auto loaded = LoadLibraryW(L"original_d3d11.dll")) {
        if (matchesPath(loaded, *expected)) return loaded;
        FreeLibrary(loaded);
    }
    return nullptr;
}

inline bool belongsToModule(void* address, HMODULE expected) noexcept {
    if (!address || !expected) return false;
    HMODULE owner = nullptr;
    return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                              reinterpret_cast<LPCWSTR>(address), &owner) &&
           owner == expected;
}

inline void* psSetSrvsTarget(Context* context) noexcept {
    return context ? (*reinterpret_cast<void***>(context))[8] : nullptr;
}

// For isolated tests. The caller must guarantee that no hooked call is still running.
// The game module keeps its hooks for the process lifetime. Returns false and keeps
// the remaining state if a hook cannot be removed.
inline bool uninstall() noexcept {
    for (std::size_t i = 0; i < activeSlots; ++i) {
        if (!hookedTargets[i]) continue;
        if (MH_RemoveHook(hookedTargets[i]) != MH_OK) return false;
        hookedTargets[i] = nullptr;
        originals[i].store(nullptr, std::memory_order_release);
    }
    activeSlots = 0;
    seenFirstCall.store(false, std::memory_order_relaxed);
    seenFirstT70.store(false, std::memory_order_relaxed);
    seenFirstReplaced.store(false, std::memory_order_relaxed);
    sharedTable().reset();
    reader = nullptr;
    onEvent = nullptr;
    return true;
}

inline InstallStatus install(Read read, D3D_DRIVER_TYPE driver = D3D_DRIVER_TYPE_HARDWARE,
                             OnEvent eventCallback = nullptr) {
    InstallStatus status{};
    const auto runtime = loadSystemD3d11();
    if (!runtime) {
        status.failure = "the system d3d11.dll is unavailable";
        return status;
    }
    const auto create = reinterpret_cast<decltype(&D3D11CreateDevice)>(
        GetProcAddress(runtime, "D3D11CreateDevice"));
    ComPtr<ID3D11Device> device;
    ComPtr<Context> context;
    constexpr D3D_FEATURE_LEVEL levels[]{D3D_FEATURE_LEVEL_11_0};
    if (!create || FAILED(create(nullptr, driver, nullptr, 0, levels, 1, D3D11_SDK_VERSION,
                                 &device, nullptr, &context))) {
        status.failure = "the discovery device could not be created";
        return status;
    }

    // Windows d3d11.dll swaps ID3D11DeviceContext::PSSetShaderResources across
    // distinct implementations for unprotected, multithread-entry, multithread-steady,
    // unprotected-entry, and deferred contexts. Discover all of them before hooking.
    std::array<void*, maxSlots> candidates{};
    std::size_t candidateCount = 0;
    const auto addCandidate = [&](void* target) {
        if (!target || candidateCount >= maxSlots || !belongsToModule(target, runtime)) return false;
        for (std::size_t i = 0; i < candidateCount; ++i) {
            if (candidates[i] == target) return true;
        }
        candidates[candidateCount++] = target;
        return true;
    };

    View* nullSrv = nullptr;
    void* const immUnprotected = psSetSrvsTarget(context.Get());
    const bool hasImm = addCandidate(immUnprotected);
    context->PSSetShaderResources(0, 1, &nullSrv);
    addCandidate(psSetSrvsTarget(context.Get()));

    void* immMultithreadedSteady = nullptr;
    ComPtr<ID3D10Multithread> multithread;
    if (SUCCEEDED(context.As(&multithread)) && multithread) {
        multithread->SetMultithreadProtected(TRUE);
        addCandidate(psSetSrvsTarget(context.Get()));
        context->PSSetShaderResources(0, 1, &nullSrv);
        immMultithreadedSteady = psSetSrvsTarget(context.Get());
        addCandidate(immMultithreadedSteady);
        multithread->SetMultithreadProtected(FALSE);
        addCandidate(psSetSrvsTarget(context.Get()));
        context->PSSetShaderResources(0, 1, &nullSrv);
        addCandidate(psSetSrvsTarget(context.Get()));
    }

    void* deferredTarget = nullptr;
    ComPtr<Context> deferredContext;
    if (SUCCEEDED(device->CreateDeferredContext(0, &deferredContext)) && deferredContext) {
        deferredTarget = psSetSrvsTarget(deferredContext.Get());
        addCandidate(deferredTarget);
        deferredContext->PSSetShaderResources(0, 1, &nullSrv);
        addCandidate(psSetSrvsTarget(deferredContext.Get()));
    }

    if (!hasImm || candidateCount == 0) {
        status.failure = "PSSetShaderResources is outside the system d3d11.dll";
        return status;
    }

    reader = read;
    onEvent = eventCallback;
    seenFirstCall.store(false, std::memory_order_relaxed);
    seenFirstT70.store(false, std::memory_order_relaxed);
    seenFirstReplaced.store(false, std::memory_order_relaxed);

    activeSlots = 0;
    for (std::size_t i = 0; i < candidateCount; ++i) {
        const auto hook = hooks::install(candidates[i], reinterpret_cast<void*>(detours[activeSlots]),
                                         originals[activeSlots]);
        if (!hook) {
            if (status.firstHookFailure) status.firstHookFailure = hook;
            continue;
        }
        hookedTargets[activeSlots] = candidates[i];
        if (candidates[i] == immUnprotected) status.immediate = true;
        if (candidates[i] == immMultithreadedSteady) status.multithreaded = true;
        if (candidates[i] == deferredTarget) status.deferred = true;
        ++activeSlots;
    }
    status.hookedCount = activeSlots;

    if (!status) {
        reader = nullptr;
        onEvent = nullptr;
    }
    return status;
}
}
