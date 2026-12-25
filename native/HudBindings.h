#pragma once

#include "editor/InterfaceIcons.h"
#include <MinHook.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <atomic>

namespace nioh::icons::hud {
using Microsoft::WRL::ComPtr;
using View = ID3D11ShaderResourceView;
using Context = ID3D11DeviceContext;
using Bind = void (STDMETHODCALLTYPE*)(Context*, UINT, UINT, View* const*);
using Read = std::optional<HudTiles> (*)();
inline std::atomic<Bind> original{};
inline Read reader{};

// 3DMigoto binds a second reference to our atlas at t70 for the two UI
// shaders only. Replace that reference, leaving the actual atlas untouched.
struct Table {
    ComPtr<View> marker, view;
    HudTiles tiles{};
    ULONGLONG next{};

    View* resolve(View* source) {
        if (marker.Get() != source) {
            ComPtr<ID3D11Resource> resource;
            ComPtr<ID3D11Texture2D> texture;
            source->GetResource(&resource);
            if (!resource || FAILED(resource.As(&texture))) return source;
            D3D11_TEXTURE2D_DESC desc{};
            texture->GetDesc(&desc);
            if (desc.Width != 768 || desc.Height != 480) return source;
            marker = source;
            view.Reset();
            next = 0;
        }
        const auto now = GetTickCount64();
        if (now >= next) {
            next = now + 100;
            const auto values = reader();
            if (values && (!view || tiles != *values)) {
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
                view.Reset();
                if (FAILED(device->CreateTexture2D(&desc, &data, &texture)) ||
                    FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &view)))
                    return source;
                tiles = *values;
            }
        }
        return view ? view.Get() : source;
    }
};

inline void STDMETHODCALLTYPE bind(Context* context, UINT start, UINT count,
                                   View* const* views) noexcept {
    const auto forward = original.load(std::memory_order_acquire);
    if (start == 70 && count == 1 && views && *views) {
        try {
            thread_local Table table;
            auto* replacement = table.resolve(*views);
            forward(context, start, count, &replacement);
            return;
        } catch (...) {
            // Unmodified marker dimensions tell the shader to fall back.
        }
    }
    forward(context, start, count, views);
}

inline bool install(Read read, D3D_DRIVER_TYPE driver = D3D_DRIVER_TYPE_HARDWARE) {
    wchar_t dir[MAX_PATH]{};
    const auto n = GetSystemDirectoryW(dir, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    // Obtain the runtime context method without creating a swap chain or
    // asking the game's local graphics proxy to initialize a second time.
    const auto runtime = LoadLibraryW((std::wstring(dir) + L"\\d3d11.dll").c_str());
    if (!runtime) return false;
    const auto create = reinterpret_cast<decltype(&D3D11CreateDevice)>(
        GetProcAddress(runtime, "D3D11CreateDevice"));
    ComPtr<ID3D11Device> device;
    ComPtr<Context> context;
    if (!create || FAILED(create(nullptr, driver, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                                 &device, nullptr, &context))) return false;
    // ID3D11DeviceContext::PSSetShaderResources follows VSSetConstantBuffers.
    auto* target = (*reinterpret_cast<void***>(context.Get()))[8];
    void* trampoline{};
    if (MH_CreateHook(target, reinterpret_cast<void*>(bind), &trampoline) != MH_OK) return false;
    reader = read;
    original.store(reinterpret_cast<Bind>(trampoline), std::memory_order_release);
    if (MH_EnableHook(target) == MH_OK) return true;
    MH_RemoveHook(target);
    return false;
}
}
