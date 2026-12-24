#pragma once

#include <cstdint>

namespace nioh::icons::editor {
inline constexpr std::uintptr_t deliverTextRva = 0xDDAF90;
inline constexpr std::uintptr_t symbolCallerRva = 0xBCF219;
inline constexpr std::uintptr_t weakAttackMenuRowRva = 0x1262E00;

inline bool isWeakAttackDelivery(std::uintptr_t image, std::uintptr_t caller,
                                 std::uintptr_t menuRow, std::uint32_t control) noexcept {
    return image && caller == image + symbolCallerRva &&
        menuRow == image + weakAttackMenuRowRva && control == 11;
}
}
