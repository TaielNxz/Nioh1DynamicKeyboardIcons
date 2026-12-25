#pragma once

#include "EditorAtlas.h"
#include "EditorPromptPresenter.h"
#include <array>
#include <cstdint>

namespace nioh::icons {

struct InterfaceTiles {
    std::array<int, 2> tiles{-1, -1};
    std::uint8_t count = 0;
};

// A controller glyph is not an action. Resolve semantic action tokens,
// verified code-specific menu/tutorial tokens (code 0 vs code 8), and
// paired directional tokens (UP_DOWN, LEFT_RIGHT, RIGHT_STICK_UD/LR, LEFT_STICK_UD).
template<class Read>
InterfaceTiles interfaceTiles(const EditorPromptHistory& history, std::u16string_view name,
                              unsigned profile, const Read& read, unsigned code = 0) {
    if (profile > 1) return {};

    // A gameplay read must never change last-assigned history.
    auto snapshot = history;
    const auto resolve = [&](unsigned group, unsigned row) -> int {
        const auto fields = read(group, row);
        if (!fields) return -1;
        const auto icon = snapshot.presentRow(
            {{Screen::AssignmentEditor, group, row, profile}, 11, u"^00~ACTION~", *fields},
            [&](unsigned sibling) { return read(group, sibling); });
        // One native symbol slot cannot express a chord safely.
        if (!icon || icon->size() != 11) return -1;
        return atlas::decode(std::u16string_view(*icon).substr(4, 6));
    };

    const auto single = [](int tile) -> InterfaceTiles {
        return tile >= 0 ? InterfaceTiles{{tile, -1}, 1} : InterfaceTiles{};
    };

    // Paired directional symbols emit up to two adjacent tiles (deduplicated if identical).
    struct PairAction {
        std::u16string_view name;
        unsigned requiredCode; // 0 or 8
        unsigned groupA, rowA;
        unsigned groupB, rowB;
    };
    static constexpr PairAction pairs[]{
        {u"UP_DOWN",        0, 3, 8,  3, 9},
        {u"LEFT_RIGHT",     0, 3, 10, 3, 11},
        {u"RIGHT_STICK_UD", 0, 3, 16, 3, 17},
        {u"LEFT_STICK_UD",  0, 3, 25, 3, 26},
        {u"UP_DOWN",        8, 2, 9,  2, 10},
        {u"LEFT_RIGHT",     8, 2, 7,  2, 8},
        {u"RIGHT_STICK_LR", 8, 1, 3,  1, 4},
    };
    for (const auto& pair : pairs) {
        if (pair.name != name || pair.requiredCode != code) continue;
        const int a = resolve(pair.groupA, pair.rowA);
        const int b = resolve(pair.groupB, pair.rowB);
        if (a < 0 || b < 0) return {};
        if (a == b) return {{a, -1}, 1};
        return {{a, b}, 2};
    }

    enum class Scope : std::uint8_t { Any, Code0, Code8 };
    struct Action {
        std::u16string_view name;
        unsigned group, row;
        Scope scope = Scope::Any;
        int fallbackRow = -1;
    };
    static constexpr Action actions[]{
        // Group 0: Actions
        {u"LIGHT_ATTACK", 0, 0}, {u"HARD_ATTACK", 0, 1}, {u"DASH", 0, 2, Scope::Any, 3},
        {u"INTERACT", 0, 5}, {u"DII_MOVE_FORWARD", 0, 7},
        {u"SHORTCUT_1", 0, 12}, {u"SHORTCUT_2", 0, 13},
        {u"SHORTCUT_3", 0, 14}, {u"SHORTCUT_4", 0, 15}, {u"CHANGE_SHORTCUT", 0, 16},
        {u"GUARD", 0, 18}, {u"DII_LIVING_WEAPON", 0, 19},
        {u"STATUS_MENU", 0, 20}, {u"GESTURE_MENU", 0, 21},
        {u"SUPPORT", 0, 20, Scope::Code0},
        // Group 1: Camera / Ranged
        {u"LOCK_ON", 1, 0}, {u"TPS", 1, 7}, {u"SHOT", 1, 8},
        {u"NORMAL_BULLET", 1, 11}, {u"SPECIAL_BULLET", 1, 12},
        {u"L2", 1, 7, Scope::Code8}, {u"R2", 1, 8, Scope::Code8},
        {u"R3", 1, 10, Scope::Code8},
        // Group 2: Stance
        {u"STANCE", 2, 0}, {u"UPPER_STANCE", 2, 1}, {u"MIDDLE_STANCE", 2, 2},
        {u"LOWER_STANCE", 2, 3}, {u"SHEATHE", 2, 6},
        {u"R1", 2, 0, Scope::Code8},
        // Skill-list / combat variants (code 8 only; stance-change CROSS is
        // rewritten to LOWER_STANCE before tag parsing so code-8 CROSS is Dodge).
        {u"STANCE_S", 2, 0, Scope::Code8}, {u"LIGHT_ATTACK_S", 0, 0, Scope::Code8},
        {u"HARD_ATTACK_S", 0, 1, Scope::Code8}, {u"GUARD_S", 0, 18, Scope::Code8},
        {u"CROSS_S", 0, 2, Scope::Code8, 3}, {u"CROSS", 0, 2, Scope::Code8, 3},
        // Group 3: Menus (code 0 inline tokens) & Group 4: Gesture menu (code 8)
        {u"DECIDE", 3, 0, Scope::Code0}, {u"CANCEL", 3, 3, Scope::Code0},
        {u"DECIDE", 4, 8, Scope::Code8}, {u"CANCEL", 4, 12, Scope::Code8},
        {u"TRIANGLE", 3, 6, Scope::Code0}, {u"SQUARE", 3, 7, Scope::Code0},
        {u"UP", 3, 8, Scope::Code0}, {u"DOWN", 3, 9, Scope::Code0},
        {u"LEFT", 3, 10, Scope::Code0}, {u"RIGHT", 3, 11, Scope::Code0},
        {u"R3", 3, 18, Scope::Code0}, {u"HELP", 3, 19, Scope::Code0},
        {u"L1", 3, 20, Scope::Code0}, {u"R1", 3, 21, Scope::Code0},
        {u"L2", 3, 22, Scope::Code0}, {u"R2", 3, 23, Scope::Code0},
        {u"L3", 3, 24, Scope::Code0},
        // Internal HUD / non-text sprite slot aliases
        {u"DII_MENU_X", 3, 7}, {u"DII_MENU_Y", 3, 6},
        {u"DII_MENU_LB", 3, 20}, {u"DII_MENU_RB", 3, 21},
        {u"DII_MENU_LT", 3, 22}, {u"DII_MENU_RT", 3, 23},
        {u"DII_DECIDE", 3, 0}, {u"DII_MENU_L3", 3, 24}
    };
    for (const auto& action : actions) {
        if (action.name != name) continue;
        if (action.scope == Scope::Code0 && code != 0) continue;
        if (action.scope == Scope::Code8 && code != 8) continue;
        int result = resolve(action.group, action.row);
        if (result < 0 && action.fallbackRow >= 0) {
            result = resolve(action.group, static_cast<unsigned>(action.fallbackRow));
        }
        // Code-8 DECIDE/CANCEL belong to Menu::PlayerGesture (group 4), so
        // require agreement across the three gesture menu states (8/16/24 or 12/20/28).
        if (action.group == 4 && (action.row == 8 || action.row == 12) && result >= 0) {
            for (unsigned row = action.row + 8; row <= action.row + 16; row += 8)
                if (resolve(4, row) != result) return {};
        }
        return single(result);
    }
    return {};
}

template<class Read>
int interfaceTile(const EditorPromptHistory& history, std::u16string_view name,
                  unsigned profile, const Read& read, unsigned code = 0) {
    const auto resolved = interfaceTiles(history, name, profile, read, code);
    return resolved.count == 1 ? resolved.tiles[0] : -1;
}

// One-based tile IDs. Zero requests the native graphic for this slot.
//  0..5:  NORMAL_BULLET, SPECIAL_BULLET, MIDDLE_STANCE, UPPER_STANCE, LOWER_STANCE, SHEATHE
//  6..7:  DII_MENU_X, DII_MENU_Y (suppressed while Controls controller diagram is visible)
//  8..11: DII_MENU_LB, DII_MENU_RB, DII_MENU_LT, DII_MENU_RT (suppressed on Controls diagram)
// 12..14: DII_DECIDE (loading/dialogue 68x68), INTERACT (in-world 68x68/48x48), DII_MENU_L3 (700x108)
// 15:     DII_MENU_Y (Blacksmith Menu::KajiTop and Hidden Teahouse Menu::TeaTop speech balloon Y)
// 16:     DII_DECIDE (NPC dialogue 48x48 advance button in Menu::KajiTalkTop and Menu::TeaTalkTop)
struct HudVisibility {
    bool controllerDiagram = false;
    bool talkBalloon = false;
    bool npcDialogue = false;
};

using HudTiles = std::array<std::uint8_t, 17>;
template<class Read>
HudTiles hudTiles(const EditorPromptHistory& history, unsigned profile, const Read& read,
                  HudVisibility visibility = {}) {
    constexpr std::u16string_view names[]{
        u"NORMAL_BULLET", u"SPECIAL_BULLET", u"MIDDLE_STANCE", u"UPPER_STANCE",
        u"LOWER_STANCE", u"SHEATHE", u"DII_MENU_X", u"DII_MENU_Y",
        u"DII_MENU_LB", u"DII_MENU_RB", u"DII_MENU_LT", u"DII_MENU_RT",
        u"DII_DECIDE", u"INTERACT", u"DII_MENU_L3", u"DII_MENU_Y", u"DII_DECIDE"};
    HudTiles result{};
    for (unsigned i = 0; i < result.size(); ++i) {
        if (visibility.controllerDiagram && i >= 6 && i <= 11) continue;
        if (i == 15 && !visibility.talkBalloon) continue;
        if (i == 16 && !visibility.npcDialogue) continue;
        result[i] = static_cast<std::uint8_t>(1 + interfaceTile(history, names[i], profile, read));
    }
    return result;
}
}
