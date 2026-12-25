#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace nioh::icons::editor {
inline constexpr std::uintptr_t deliverTextRva = 0xDDAF90;
inline constexpr std::uintptr_t textBoxSetTextRva = 0x53D5C0;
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

// Disambiguates compound ^08~ combat/skill/tutorial prompts inside
// CTextBoxPane::SetText (0x53D5C0) before Nioh's text parser splits individual
// tokens (e.g., STANCE+CIRCLE -> SHEATHE, STANCE+CROSS -> LOWER_STANCE,
// LEFT_STICK+UP_ARROW_S -> Move Forward, CIRCLE+HARD_ATTACK -> Living Weapon).
// Leaves unrelated or non-^08~ strings untouched.
inline std::optional<std::u16string> rewriteCompoundPrompts(std::u16string_view text) {
    if (text.find(u"^08~") == std::u16string_view::npos) return std::nullopt;

    std::u16string out(text);
    bool changed = false;
    const auto replaceAll = [&](std::u16string_view from, std::u16string_view to) {
        std::size_t pos = 0;
        while ((pos = out.find(from, pos)) != std::u16string::npos) {
            out.replace(pos, from.size(), to);
            pos += to.size();
            changed = true;
        }
    };

    // Forward movement compound in low-stance combo enders (e.g. Heaven Flash):
    // ^08~LEFT_STICK~^08~UP_ARROW_S~ / ^08~LEFT_STICK_S~^08~UP_ARROW_S~ -> Move Forward (0/7).
    replaceAll(u"^08~LEFT_STICK~^08~UP_ARROW_S~", u"^08~DII_MOVE_FORWARD~");
    replaceAll(u"^08~LEFT_STICK_S~^08~UP_ARROW_S~", u"^08~DII_MOVE_FORWARD~");

    // Hold Stance + Sheathe skill commands (Iai Quickdraw, Sign of the Cross, Night Rain):
    if (out.find(u"^08~STANCE_S~") != std::u16string::npos) {
        replaceAll(u"^08~CIRCLE_S~", u"^08~SHEATHE~");
    }

    // Living Weapon / Guardian Spirit Skill: ^08~CIRCLE~ + ^08~HARD_ATTACK~ (ASCII '+' or fullwidth '＋').
    // Run BEFORE the STANCE block so multi-line text containing both STANCE and
    // CIRCLE+HARD_ATTACK does not rewrite Living Weapon's CIRCLE to SHEATHE.
    constexpr std::u16string_view circleTok = u"^08~CIRCLE~";
    constexpr std::u16string_view hardTok = u"^08~HARD_ATTACK~";
    constexpr std::u16string_view livingTok = u"^08~DII_LIVING_WEAPON~";
    std::size_t searchPos = 0;
    while ((searchPos = out.find(circleTok, searchPos)) != std::u16string::npos) {
        std::size_t p = searchPos + circleTok.size();
        while (p < out.size() && out[p] == u' ') ++p;
        if (p < out.size() && (out[p] == u'+' || out[p] == u'\uFF0B')) {
            ++p;
            while (p < out.size() && out[p] == u' ') ++p;
            if (p + hardTok.size() <= out.size() &&
                std::u16string_view(out).substr(p, hardTok.size()) == hardTok) {
                out.replace(searchPos, p + hardTok.size() - searchPos, livingTok);
                searchPos += livingTok.size();
                changed = true;
                continue;
            }
        }
        searchPos += circleTok.size();
    }

    // Stance change & Sheathe instructions containing ^08~STANCE~:
    if (out.find(u"^08~STANCE~") != std::u16string::npos) {
        replaceAll(u"^08~TRIANGLE~", u"^08~UPPER_STANCE~");
        replaceAll(u"^08~SQUARE~", u"^08~MIDDLE_STANCE~");
        replaceAll(u"^08~CROSS~", u"^08~LOWER_STANCE~");
        replaceAll(u"^08~CIRCLE~", u"^08~SHEATHE~");
    }

    return changed ? std::optional<std::u16string>(std::move(out)) : std::nullopt;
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
