#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace nioh::icons::editor {
inline constexpr std::uintptr_t deliverTextRva = 0xDDAF90;
inline constexpr std::uintptr_t symbolCallerRva = 0xBCF219;
struct EditorDelivery {
    std::uint32_t group;
    std::uint32_t row;
    std::uintptr_t assignmentOffset;
};

inline std::optional<EditorDelivery> resolveEditorDelivery(
    std::uintptr_t image, std::uintptr_t caller, std::uintptr_t menuRow,
    std::uint32_t control) noexcept {
    if (!image || caller != image + symbolCallerRva || menuRow < image || control != 11) {
        return std::nullopt;
    }
    struct Group {
        std::uintptr_t menuStart;
        std::uintptr_t menuEnd;
        std::uintptr_t assignments;
        std::array<std::uintptr_t, 2> headings;
    };
    // Menu rows include headings; the assignment tables contain action rows only.
    constexpr Group groups[] = {
        {0x1262E00, 0x1262EB0, 0xC84, {}},
        {0x1262EB0, 0x1262F28, 0xF84, {0x1262EF0}},
        {0x1262F30, 0x1262FD8, 0x11C4, {0x1262F38, 0x1262F98}},
        {0x1262FE0, 0x12630F0, 0x14C4, {0x12630A8}},
        {0x12630F0, 0x1263200, 0x1944, {0x1263170, 0x12631B8}},
    };
    const auto menuRva = menuRow - image;
    for (std::uint32_t group = 0; group < 5; ++group) {
        const auto& table = groups[group];
        if (menuRva < table.menuStart || menuRva >= table.menuEnd) continue;
        const auto distance = menuRva - table.menuStart;
        if (distance % 8 != 0) return std::nullopt;
        auto row = static_cast<std::uint32_t>(distance / 8);
        for (const auto heading : table.headings) {
            if (menuRva == heading) return std::nullopt;
            if (heading && menuRva > heading) --row;
        }
        return EditorDelivery{group, row, table.assignments + 0x18 * row};
    }
    return std::nullopt;
}
}
