#include "EditorDelivery.h"

#include <iostream>

int main() {
    using nioh::icons::editor::resolveEditorDelivery;
    constexpr std::uintptr_t image = 0x140000000;
    constexpr auto symbolCaller = image + 0xBCF219;
    constexpr auto nameCaller = image + 0xBCF1B0;
    constexpr auto weakAttackRow = image + 0x1262E00;
    constexpr auto mediumStanceRow = image + 0x1262F48;

    const auto weak = resolveEditorDelivery(image, symbolCaller, weakAttackRow, 11);
    const auto stance = resolveEditorDelivery(image, symbolCaller, mediumStanceRow, 11);
    if (!weak || weak->group != 0 || weak->row != 0 || weak->assignmentOffset != 0xC84 ||
        !stance || stance->group != 2 || stance->row != 2 || stance->assignmentOffset != 0x11F4 ||
        resolveEditorDelivery(image, nameCaller, weakAttackRow, 11) ||
        resolveEditorDelivery(image, symbolCaller, weakAttackRow, 10) ||
        resolveEditorDelivery(0, symbolCaller, weakAttackRow, 11) ||
        resolveEditorDelivery(image, symbolCaller, weakAttackRow + 1, 11)) {
        std::cerr << "Unexpected editor delivery identity.\n";
        return 1;
    }

    unsigned counts[5]{};
    unsigned nonActions = 0;
    for (auto menu = weakAttackRow; menu < image + 0x1263200; menu += 8) {
        const auto delivery = resolveEditorDelivery(image, symbolCaller, menu, 11);
        if (!delivery) {
            ++nonActions;
        } else if (delivery->group >= 5 || delivery->row != counts[delivery->group]++) {
            std::cerr << "Unexpected action order.\n";
            return 1;
        }
    }
    // The six headings and two padding slots have no assignment records.
    if (nonActions != 8 || counts[0] != 22 || counts[1] != 14 || counts[2] != 19 ||
        counts[3] != 33 || counts[4] != 32 ||
        resolveEditorDelivery(image, symbolCaller, image + 0x1262EF0, 11) ||
        resolveEditorDelivery(image, symbolCaller, image + 0x1262F28, 11) ||
        resolveEditorDelivery(image, symbolCaller, image + 0x1263200, 11)) {
        std::cerr << "Expected exactly 120 action rows and eight non-action slots.\n";
        return 1;
    }
}
