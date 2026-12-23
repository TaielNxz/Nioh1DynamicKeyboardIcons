#include "AssignmentResolver.h"

#include <algorithm>
#include <array>

namespace nioh::icons {

namespace {

constexpr std::array<std::uint32_t, 5> actionCounts{22, 14, 19, 33, 32};

// The 80 key codes that have labels in the original game's editor catalog.
constexpr std::array<std::uint32_t, 80> vanillaKeyboardCodes{{
    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
    0x0B, 0x0C, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15,
    0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F,
    0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2A, 0x2B,
    0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35,
    0x36, 0x38, 0x39, 0x47, 0x48, 0x49, 0x4B, 0x4C, 0x4D, 0x4F,
    0x50, 0x51, 0x52, 0x53, 0x56, 0x90, 0x91, 0x92, 0x9D, 0xB8,
    0xC7, 0xC8, 0xC9, 0xCB, 0xCD, 0xCF, 0xD0, 0xD1, 0xD2, 0xD3
}};

PromptShape identifyPrompt(const ActionContext& context) noexcept {
    if (context.group == 1 && context.row == 13) return PromptShape::NoSymbol;
    if ((context.group == 0 && context.row == 19) ||
        (context.group == 2 && context.row > 0)) return PromptShape::Composite;
    return PromptShape::SingleSymbol;
}

bool supportsRequiredKey(std::uint32_t code, const InputCapabilities& capabilities) noexcept {
    return code == NoKey || capabilities.supportsKeyboard(code);
}

Binding makeBinding(std::uint32_t primary, std::uint32_t required) noexcept {
    return {primary, required == NoKey ? std::nullopt : std::optional<std::uint32_t>(required)};
}

}

bool InputCapabilities::supportsKeyboard(std::uint32_t code) const noexcept {
    if (code == 0 || code >= NoKey) return false;
    return std::binary_search(vanillaKeyboardCodes.begin(), vanillaKeyboardCodes.end(), code) ||
           additionalKeyboardCodes.test(code);
}

bool InputCapabilities::supportsMouse(std::uint32_t selector) const noexcept {
    if (selector < 9) return true;
    return selector < 11 && additionalMouseButtons.test(selector - 9);
}

Resolution resolveAssignment(const ActionContext& context,
                             const AssignmentFields& fields,
                             const InputCapabilities& capabilities) noexcept {
    if (context.screen != Screen::AssignmentEditor) return {ResolutionStatus::UnknownContext};
    if (context.group >= actionCounts.size() || context.row >= actionCounts[context.group]) {
        return {ResolutionStatus::UnknownAction};
    }
    if (context.profile > 1) return {ResolutionStatus::UnknownProfile};

    const auto shape = identifyPrompt(context);
    if (shape == PromptShape::NoSymbol) return {ResolutionStatus::NoSymbol, shape};

    const auto primary = fields.keyboardPrimary[context.profile];
    const auto required = fields.keyboardRequired[context.profile];
    const bool hasKeyboard = primary != NoKey;
    const bool hasMouse = context.profile == 1 && fields.mouseSelector != NoMouse;
    if (!hasKeyboard && !hasMouse) return {ResolutionStatus::Unassigned, shape};

    if (hasKeyboard && (!capabilities.supportsKeyboard(primary) ||
                        !supportsRequiredKey(required, capabilities))) {
        return {ResolutionStatus::UnsupportedInput, shape};
    }
    if (hasMouse && (!capabilities.supportsMouse(fields.mouseSelector) ||
                     !supportsRequiredKey(fields.mouseRequired, capabilities))) {
        return {ResolutionStatus::UnsupportedInput, shape};
    }

    Resolution result{ResolutionStatus::Resolved, shape};
    if (hasKeyboard) result.keyboard = makeBinding(primary, required);
    if (hasMouse) result.mouse = makeBinding(fields.mouseSelector, fields.mouseRequired);
    return result;
}

}
