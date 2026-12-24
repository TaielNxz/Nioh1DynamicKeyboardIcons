#include <cstdint>
#include <iostream>

namespace {
constexpr std::uintptr_t menuRow = 0x141262E00;
constexpr std::uint32_t control = 11;
constexpr char16_t text[] = u"^00~SQUARE~";
constexpr std::int32_t length = sizeof(text) / sizeof(text[0]);
int panel;
std::uintptr_t expectedCaller;
bool forwarded;
}

extern "C" std::uint8_t CallEditorDeliveryRelay(void*, std::uint32_t, const char16_t*,
                                                 std::int32_t, std::uintptr_t, std::uintptr_t*);

extern "C" std::uint8_t DeliverEditorPrompt(void* actualPanel, std::uint32_t actualControl,
                                            const char16_t* actualText, std::int32_t actualLength,
                                            std::uintptr_t caller, std::uintptr_t actualMenuRow) {
    forwarded = actualPanel == &panel && actualControl == control && actualText == text &&
        actualLength == length && actualMenuRow == menuRow && caller == expectedCaller && caller;
    return 0xA4;
}

int main() {
    const auto result = CallEditorDeliveryRelay(&panel, control, text, length, menuRow, &expectedCaller);
    if (result != 0xA4 || !forwarded) {
        std::cerr << "The relay did not preserve the delivery arguments, context, and return value.\n";
        return 1;
    }
}
