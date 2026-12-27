#pragma once

#include "HookInstall.h"
#include "HostIdentity.h"
#include "editor/EditorAtlas.h"
#include "editor/InterfaceIcons.h"
#include <MinHook.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string_view>

namespace nioh::icons::graphics {
using Handler = int (*)(void*, unsigned char, const char16_t*);
inline std::atomic<Handler> original{};
inline std::uintptr_t base{};
using ResolveAction = InterfaceTiles (*)(std::u16string_view, unsigned) noexcept;
inline ResolveAction resolveAction{};

template<class Fn>
Fn routine(std::uintptr_t rva) noexcept {
    return reinterpret_cast<Fn>(base + rva);
}

// The game copies this block into the panel's instruction stream. It can
// begin at an unaligned offset. Never retain a pointer into a temporary.
struct Data {
    void* resource;
    std::uint16_t fontWidth, fontHeight;
    int width, height;
    unsigned tile;
};
static_assert(sizeof(Data) == 24 && offsetof(Data, width) == 12);

using Callback = void (*)(void*, const void*, const float*, void*, void*);
inline void draw(void* renderer, const void* bytes, const float* xy,
                 void* clip, void* style) noexcept {
    if (!bytes || !xy) return;
    Data data{};
    std::memcpy(&data, bytes, sizeof data);
    if (!data.resource || data.tile >= 155) return;
    const float origin[]{xy[0], xy[1] + (data.fontHeight - data.height) * 0.5f};
    const short size[]{static_cast<short>(data.width), static_cast<short>(data.height)};
    const auto uv = atlas::quad(data.tile);
    using Quad = void (*)(void*, const float*, const short*, void*, const float*, void*, void*);
    routine<Quad>(0x577740)(renderer, origin, size, data.resource, uv.data(), clip, style);
}

template<class T>
T field(const void* object, std::size_t offset) noexcept {
    T result{};
    std::memcpy(&result, static_cast<const unsigned char*>(object) + offset, sizeof result);
    return result;
}

inline int handle(void* context, unsigned char code, const char16_t* token) noexcept {
    const auto fallback = original.load(std::memory_order_acquire);
    if ((code != 0 && code != 8) || !context || !token)
        return fallback(context, code, token);
    std::size_t n = 0;
    while (n < 32 && token[n]) ++n;
    if (!n || n == 32) return fallback(context, code, token);
    const std::u16string_view name(token, n);
    const int editorTile = atlas::decode(name);
    const auto* nativeToken = token;
    if (editorTile >= 0) nativeToken = u"SQUARE";
    else if (name == u"DII_MOVE_FORWARD") nativeToken = u"LEFT_STICK";
    else if (name == u"DII_LIVING_WEAPON") nativeToken = u"CIRCLE";
    const InterfaceTiles resolved = editorTile >= 0
        ? InterfaceTiles{{editorTile, -1}, 1}
        : resolveAction(name, code);
    if (resolved.count == 0 || resolved.count > resolved.tiles.size())
        return fallback(context, code, nativeToken);
    for (unsigned i = 0; i < resolved.count; ++i)
        if (resolved.tiles[i] < 0 || resolved.tiles[i] >= 155)
            return fallback(context, code, nativeToken);

    // Reuse the ordinary inline symbol's resource binding and layout scale.
    // Only our callback supplies atlas UVs. No game textures are modified.
    const auto manager = field<void*>(reinterpret_cast<void*>(base), 0x189F400);
    const auto symbols = manager ? field<void*>(manager, 0x130) : nullptr;
    using Lookup = void* (*)(void*, int);
    const auto resource = symbols ? routine<Lookup>(0xACABF0)(symbols, 2) : nullptr;
    if (!resource) return fallback(context, code, nativeToken);
    using Scale = float (*)();
    // The 08 handler scales symbols locally, independently of the editor.
    const float sx = code == 8 ? field<float>(context, 0x8B8) : routine<Scale>(0xDCFC90)();
    const float sy = code == 8 ? field<float>(context, 0x8BC) : routine<Scale>(0xDCFCC0)();
    if (!(sx >= 1.f/48 && sx <= 16 && sy >= 1.f/48 && sy <= 16))
        return fallback(context, code, nativeToken);
    const float rawFontWidth = field<float>(context, 0x9D8);
    const float rawFontHeight = field<float>(context, 0x9DC);
    if (!(rawFontWidth >= 0 && rawFontWidth <= 65535 && rawFontHeight >= 0 && rawFontHeight <= 65535))
        return fallback(context, code, nativeToken);
    const auto fontWidth = static_cast<std::uint16_t>(rawFontWidth);
    const auto fontHeight = static_cast<std::uint16_t>(rawFontHeight);
    const int iconWidth = static_cast<int>(48 * sx);
    const int iconHeight = static_cast<int>(48 * sy);
    using Emit = void (*)(void*, const Data*, unsigned);
    using Register = void (*)(void*, Callback, int);
    for (unsigned i = 0; i < resolved.count; ++i) {
        const Data data{resource, fontWidth, fontHeight, iconWidth, iconHeight,
                        static_cast<unsigned>(resolved.tiles[i])};
        routine<Emit>(0x56FC90)(context, &data, sizeof data);
        routine<Register>(0x56FAF0)(context, draw, data.width);
    }
    return 0;
}

// Returns the missing requirement, or null when the local graphics package is usable.
inline const char* missingRequirement() {
    const auto hostPath = host::modulePath(nullptr);
    if (!hostPath) return "the game path is unavailable";
    const auto root = hostPath->parent_path();
    if (!GetModuleHandleW((root / L"d3d11.dll").c_str()))
        return "the local 3DMigoto d3d11.dll is not loaded";
    const auto dir = root / L"DynamicInputIconsPreview";
    std::error_code ec;
    if (std::filesystem::file_size(dir / L"atlas48.dds", ec) != 128 + 768 * 480 * 4 || ec)
        return "atlas48.dds is missing or has an unexpected size";
    // Every custom wrapper includes both shared shader files.
    for (const auto* name : {L"buttons.ini", L"EditorAtlas.hlsl", L"HudIcons.hlsl",
                             L"Custom_5e67cf9d8f543409.hlsl", L"Custom_f0eccd5df771e1a1.hlsl",
                             L"5e67cf9d8f543409-ps_replace.txt", L"f0eccd5df771e1a1-ps_replace.txt"})
        if (!std::filesystem::is_regular_file(dir / name, ec))
            return "a required preview shader or buttons.ini is missing";
    return nullptr;
}

inline hooks::InstallResult install(std::uintptr_t image, ResolveAction resolver) {
    if (const auto* missing = missingRequirement()) return {missing};
    struct Signature { std::uintptr_t rva; unsigned char bytes[6]; };
    constexpr Signature expected[]{
        {0xDDDD30, {0x48,0x89,0x5C,0x24,0x10,0x48}},
        {0xACABF0, {0x40,0x53,0x48,0x83,0xEC,0x20}},
        {0xDCFC90, {0x48,0x8B,0x05,0x49,0xD9,0xB4}},
        {0xDCFCC0, {0x48,0x8B,0x05,0x19,0xD9,0xB4}},
        {0x56FC90, {0x40,0x53,0x55,0x57,0x48,0x83}},
        {0x56FAF0, {0x48,0x83,0xEC,0x28,0x66,0x44}},
        {0x577740, {0x48,0x89,0x5C,0x24,0x10,0x48}}
    };
    for (const auto& sig : expected)
        if (std::memcmp(reinterpret_cast<void*>(image + sig.rva), sig.bytes, sizeof sig.bytes))
            return {"the inline symbol code did not match the supported build"};
    base = image;
    resolveAction = resolver;
    auto* target = reinterpret_cast<void*>(image + 0xDDDD30);
    return hooks::install(target, reinterpret_cast<void*>(handle), original);
}
}
