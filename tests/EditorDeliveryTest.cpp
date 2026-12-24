#include "EditorDelivery.h"

#include <iostream>

int main() {
    using nioh::icons::editor::isWeakAttackDelivery;
    constexpr std::uintptr_t image = 0x140000000;
    constexpr auto symbolCaller = image + 0xBCF219;
    constexpr auto nameCaller = image + 0xBCF1B0;
    constexpr auto weakAttackRow = image + 0x1262E00;
    constexpr auto mediumStanceRow = image + 0x1262F48;

    if (!isWeakAttackDelivery(image, symbolCaller, weakAttackRow, 11) ||
        isWeakAttackDelivery(image, symbolCaller, mediumStanceRow, 11) ||
        isWeakAttackDelivery(image, nameCaller, weakAttackRow, 11) ||
        isWeakAttackDelivery(image, symbolCaller, weakAttackRow, 10) ||
        isWeakAttackDelivery(0, symbolCaller, weakAttackRow, 11)) {
        std::cerr << "The delivery gate must accept only the Weak Attack symbol call.\n";
        return 1;
    }
}
