#pragma once

#include "EditorAtlas.h"
#include "EditorPromptPresenter.h"

namespace nioh::icons {

// A controller glyph is not an action. Only resolve names that identify a
// binding, or names whose candidate contexts agree on the same tile.
template<class Read>
int interfaceTile(const EditorPromptHistory& history, std::u16string_view name,
                  unsigned profile, const Read& read) {
    if (profile > 1) return -1;
    struct Action { std::u16string_view name; unsigned group, row; };
    static constexpr Action actions[]{
        {u"LIGHT_ATTACK",0,0}, {u"HARD_ATTACK",0,1}, {u"DASH",0,2},
        {u"INTERACT",0,5}, {u"SHORTCUT_1",0,12}, {u"SHORTCUT_2",0,13},
        {u"SHORTCUT_3",0,14}, {u"SHORTCUT_4",0,15}, {u"CHANGE_SHORTCUT",0,16},
        {u"GUARD",0,18}, {u"STATUS_MENU",0,20}, {u"GESTURE_MENU",0,21},
        {u"LOCK_ON",1,0}, {u"TPS",1,7}, {u"SHOT",1,8},
        {u"NORMAL_BULLET",1,11}, {u"SPECIAL_BULLET",1,12},
        {u"STANCE",2,0}, {u"UPPER_STANCE",2,1}, {u"MIDDLE_STANCE",2,2},
        {u"LOWER_STANCE",2,3}, {u"SHEATHE",2,6},
        {u"DECIDE",3,0}, {u"CANCEL",3,3}
    };
    for (const auto& action : actions) {
        if (action.name != name) continue;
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
        if (action.group == 3 && result >= 0) {
            const unsigned first = action.row == 0 ? 8 : 12;
            for (unsigned row = first; row <= first + 16; row += 8)
                if (resolve(4, row) != result) return -1;
        }
        return result;
    }
    return -1;
}
}
