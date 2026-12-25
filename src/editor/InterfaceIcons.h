#pragma once

#include "EditorAtlas.h"
#include "EditorPromptPresenter.h"

namespace nioh::icons {

// A controller glyph is not an action. Only resolve names that identify a
// binding, verified code-0 menu tab/page tokens, or names whose candidate
// contexts agree on the same tile.
template<class Read>
int interfaceTile(const EditorPromptHistory& history, std::u16string_view name,
                  unsigned profile, const Read& read, unsigned code = 0) {
    if (profile > 1) return -1;
    struct Action { std::u16string_view name; unsigned group, row; bool code0Only = false; };
    static constexpr Action actions[]{
        {u"LIGHT_ATTACK",0,0}, {u"HARD_ATTACK",0,1}, {u"DASH",0,2},
        {u"INTERACT",0,5}, {u"SHORTCUT_1",0,12}, {u"SHORTCUT_2",0,13},
        {u"SHORTCUT_3",0,14}, {u"SHORTCUT_4",0,15}, {u"CHANGE_SHORTCUT",0,16},
        {u"GUARD",0,18}, {u"STATUS_MENU",0,20}, {u"GESTURE_MENU",0,21},
        {u"LOCK_ON",1,0}, {u"TPS",1,7}, {u"SHOT",1,8},
        {u"NORMAL_BULLET",1,11}, {u"SPECIAL_BULLET",1,12},
        {u"STANCE",2,0}, {u"UPPER_STANCE",2,1}, {u"MIDDLE_STANCE",2,2},
        {u"LOWER_STANCE",2,3}, {u"SHEATHE",2,6},
        {u"DECIDE",3,0}, {u"CANCEL",3,3},
        {u"L1",3,20,true}, {u"R1",3,21,true}, {u"L2",3,22,true}, {u"R2",3,23,true},
        {u"DII_MENU_X",3,7}, {u"DII_MENU_Y",3,6},
        {u"DII_MENU_LB",3,20}, {u"DII_MENU_RB",3,21},
        {u"DII_MENU_LT",3,22}, {u"DII_MENU_RT",3,23}
    };
    for (const auto& action : actions) {
        if (action.name != name) continue;
        if (action.code0Only && code != 0) continue;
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
        const int result = resolve(action.group, action.row);
        if (action.group == 3 && action.row <= 3 && result >= 0) {
            const unsigned first = action.row == 0 ? 8 : 12;
            for (unsigned row = first; row <= first + 16; row += 8)
                if (resolve(4, row) != result) return -1;
        }
        return result;
    }
    return -1;
}

// One-based tile IDs. Zero requests the native graphic for this slot.
//  0..5:  NORMAL_BULLET, SPECIAL_BULLET, MIDDLE_STANCE, UPPER_STANCE, LOWER_STANCE, SHEATHE
//  6..7:  DII_MENU_X, DII_MENU_Y
//  8..11: DII_MENU_LB, DII_MENU_RB, DII_MENU_LT, DII_MENU_RT
using HudTiles = std::array<std::uint8_t, 12>;
template<class Read>
HudTiles hudTiles(const EditorPromptHistory& history, unsigned profile, const Read& read) {
    constexpr std::u16string_view names[]{
        u"NORMAL_BULLET", u"SPECIAL_BULLET", u"MIDDLE_STANCE", u"UPPER_STANCE",
        u"LOWER_STANCE", u"SHEATHE", u"DII_MENU_X", u"DII_MENU_Y",
        u"DII_MENU_LB", u"DII_MENU_RB", u"DII_MENU_LT", u"DII_MENU_RT"};
    HudTiles result{};
    for (unsigned i = 0; i < result.size(); ++i)
        result[i] = static_cast<std::uint8_t>(1 + interfaceTile(history, names[i], profile, read));
    return result;
}
}
