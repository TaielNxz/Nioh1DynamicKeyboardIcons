#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace nioh::icons::editor {
inline constexpr std::uintptr_t deliverTextRva = 0xDDAF90;
inline constexpr std::uintptr_t symbolCallerRva = 0xBCF219;
inline constexpr std::uintptr_t gestureCaptionCallerRva = 0xC5C755;
inline constexpr std::uint32_t gestureCaptionControl = 0x3E;

struct EditorDelivery {
    std::uint32_t group;
    std::uint32_t row;
    std::uintptr_t assignmentOffset;
};

struct GesturePromptAction {
    std::u16string_view token;
    std::uint32_t group;
    std::uint32_t row;
};

// Menu::PlayerGesture ([[image+0x189F400]+0x120]) selects the group-4 action
// row for its literal TRIANGLE / SQUARE caption markers from G+0x160 and G+0x154.
inline std::optional<GesturePromptAction> resolveGesturePromptAction(
    std::uint32_t g160, std::uint32_t g154) noexcept {
    if (g160 == 0 && g154 == 1) return GesturePromptAction{u"^08~TRIANGLE~", 4, 11};
    if (g160 == 1 && g154 == 1) return GesturePromptAction{u"^08~SQUARE~", 4, 19};
    if (g160 == 1 && g154 == 0) return GesturePromptAction{u"^08~SQUARE~", 4, 27};
    return std::nullopt;
}

inline std::optional<std::u16string> rewriteGestureCaption(
    std::u16string_view caption, std::u16string_view token,
    std::u16string_view formattedAtlasPrompt) {
    constexpr std::u16string_view editorPrefix = u"^00~DII";
    constexpr std::u16string_view inlinePrefix = u"^08~DII";
    if (token.empty() || formattedAtlasPrompt.find(editorPrefix) == std::u16string_view::npos) {
        return std::nullopt;
    }
    const auto first = caption.find(token);
    if (first == std::u16string_view::npos) return std::nullopt;

    std::u16string scaled(formattedAtlasPrompt);
    std::size_t pos = 0;
    while ((pos = scaled.find(editorPrefix, pos)) != std::u16string::npos) {
        scaled.replace(pos, editorPrefix.size(), inlinePrefix);
        pos += inlinePrefix.size();
    }

    std::u16string result;
    result.reserve(caption.size() + scaled.size());
    std::size_t cursor = 0;
    while ((pos = caption.find(token, cursor)) != std::u16string_view::npos) {
        result.append(caption.substr(cursor, pos - cursor));
        result.append(scaled);
        cursor = pos + token.size();
    }
    result.append(caption.substr(cursor));
    return result;
}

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
